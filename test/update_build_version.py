#!/usr/bin/env python3
import os
import re
import shutil
import subprocess
import tempfile
from datetime import datetime, timezone
from pathlib import Path

root = Path(__file__).resolve().parents[1]


def check_numeric_versions(header):
    for component in ("MAJOR", "MINOR", "PATCH"):
        match = re.search(
            rf"#define\s+VSCPWORKS_{component}_VERSION\s+([0-9]+)", header
        )
        assert match, f"{component} macro missing"
        assert re.fullmatch(r"0|[1-9][0-9]*", match[1]), (
            f"{component} must be a decimal literal without leading zeros: {match[1]}"
        )


check_numeric_versions((root / "src" / "version.h").read_text(encoding="utf-8"))

def set_version(text, major, minor, patch):
    for component, value in (("MAJOR", major), ("MINOR", minor), ("PATCH", patch)):
        text = re.sub(
            rf"(#define\s+VSCPWORKS_{component}_VERSION\s+)[0-9]+",
            rf"\g<1>{value}",
            text,
        )
    return text


def run_update(script, source, year, month):
    env = os.environ.copy()
    env["SOURCE_DATE_EPOCH"] = str(
        int(datetime(year, month, 15, tzinfo=timezone.utc).timestamp())
    )
    env["TZ"] = "UTC"
    subprocess.run(
        ["cmake", f"-DSOURCE_DIR={source}", "-P", str(script)],
        env=env,
        check=True,
    )


def check_version(source, year, month, patch):
    header = (source / "src" / "version.h").read_text(encoding="utf-8")
    check_numeric_versions(header)
    yy = year % 100
    for component, value in (("MAJOR", yy), ("MINOR", month), ("PATCH", patch)):
        match = re.search(rf"#define\s+VSCPWORKS_{component}_VERSION\s+([0-9]+)", header)
        assert match and match[1] == str(value), (
            f"{year}-{month:02d}: {component} should be {value}, got {match and match[1]}"
        )
    assert re.search(
        rf'#define\s+VSCPWORKS_DISPLAY_VERSION\s+"{yy}\.{month:02d}\.{patch}"',
        header,
    ), f"{year}-{month:02d}: display version should be {yy}.{month:02d}.{patch}"
    doc_vars = (source / "docs" / "variables.xml").read_text(encoding="utf-8")
    assert re.search(
        rf"<document-version>{yy}\.{month}\.{patch}</document-version>",
        doc_vars,
    ), f"{year}-{month:02d}: documentation version should be {yy}.{month}.{patch}"


script = root / "cmake" / "update_build_version.cmake"

with tempfile.TemporaryDirectory() as directory:
    source = Path(directory)
    (source / "src").mkdir()
    (source / "docs").mkdir()
    shutil.copyfile(root / "docs" / "variables.xml", source / "docs" / "variables.xml")
    # Start from a known version, independent of the committed one
    header = (root / "src" / "version.h").read_text(encoding="utf-8")
    (source / "src" / "version.h").write_text(
        set_version(header, 26, 1, 5), encoding="utf-8"
    )

    # The build counter increments within a month...
    run_update(script, source, 2026, 1)
    check_version(source, 2026, 1, 6)
    run_update(script, source, 2026, 1)
    check_version(source, 2026, 1, 7)

    # ...and resets to 0 when the month changes
    for month in range(2, 13):
        run_update(script, source, 2026, month)
        check_version(source, 2026, month, 0)
        run_update(script, source, 2026, month)
        check_version(source, 2026, month, 1)

    # A new year with the same month number also resets the counter
    run_update(script, source, 2027, 12)
    check_version(source, 2027, 12, 0)

print("update_build_version: OK")
