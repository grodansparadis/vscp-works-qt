# MQTT raw explorer

The MQTT raw explorer is a general MQTT tool. It shows any MQTT traffic on a broker, not only VSCP events, organized as a topic tree, and it lets you publish arbitrary payloads. It is useful for looking at what is really published on a broker, for finding topics used by VSCP nodes and for debugging MQTT based setups.

## Opening the window

- Right-click on an **MQTT** connection in the main window connection tree and select `MQTT raw explorer`. The broker, credentials and TLS settings of that connection are used.
- Right-click on the **Raw MQTT Connections** item in the connection tree and select `Add new raw MQTT connection...`, or choose **Raw MQTT** in the `File/New connection...` dialog. A raw MQTT connection holds broker URL, port, username/password, keepalive, TLS/SSL settings and lists of topics to subscribe and publish to. The `Test...` button checks that the broker can be reached.
- Select `MQTT raw explorer window...` in the main window **File** menu or on the toolbar.

## Connecting

The explorer attempts to connect when it opens. Use `Connect` to retry or reconnect; the button shows `Connecting...` while the connection is set up and `Disconnect` when connected. The badge at the right of the toolbar shows the connection state: green when connected, amber while connecting or when receiving is paused, and grey when disconnected. The line at the bottom of the window shows the result of the last action, for example the reason a connection failed.

- **Pause/Resume** - Temporarily stop adding incoming messages to the display. The connection is kept open.
- **Messages** (receive mode, on the toolbar)
  - `Append all` - Every message is added under its topic (the last 250 messages per topic are kept).
  - `Replace per topic` - Only the latest message is kept for each topic. This gives a "current state" view of the broker.

## Appearance

Use the theme action at the right of the toolbar to switch between dark and light themes. It displays `Light theme` while the dark theme is active and `Dark theme` while the light theme is active. The selected theme is saved with the connection. New connections use the default in [settings](settings.md?id=general).

## Subscribing

When the connection is established, all subscribe topics defined in the connection settings are subscribed to automatically (QoS 0).

Enter a topic in the `Subscribe` group, select QoS and press `Subscribe`. MQTT wildcards `+` (one level) and `#` (all remaining levels) can be used. `Unsubscribe` removes the subscription for the entered topic.

The **Subscribe** menu has the same functions, plus:

- `Subscribe configured topics` - Subscribe again to all topics defined in the connection settings.
- `Clear subscriptions` - Clear the window's list of tracked subscriptions (no unsubscribe is sent to the broker).

## Topic tree and message details

Received messages are shown in a tree built from the topic levels. A topic node shows the last payload as a preview and the number of topics/messages below it. Expand a topic to see its subtopics. Select a topic to inspect its messages in the **History** tab in the right pane.

The details pane shows the selected topic's latest message:

| Field | Description |
| ----- | ----------- |
| Topic | Full topic of the message. |
| Timestamp | When the message was received. |
| Format | Detected payload format, `JSON`, `XML`, `Text` or `Binary`. |
| QoS | QoS of the message. |
| Retained | `yes` if this is a retained message. |
| Bytes | Payload size. |
| Message id | MQTT message id (if any). |
| Payload | Decoded payload. JSON is shown as an expandable, colorized tree and XML is pretty printed. |
| Raw payload | The payload exactly as received. |

Selecting a topic node instead shows a summary of the branch and the last payload.

Payloads larger than 256 KiB are not decoded (shown as `Payload skipped for performance`) to keep the window responsive.

The **Plot** tab charts plain numeric payloads from the selected topic's stored messages, not values from its subtopics. The **Diff** tab compares the selected History message (or the latest message) with its predecessor. Selecting an older history entry keeps that selection as new messages arrive, while the entry remains in the displayed history. Comparisons requiring more than one million matrix cells show a size-limit message instead of allocating an unbounded diff.

## Searching and filtering

The two fields above the topic tree search and filter what is shown.

- **Search topics** (left field) - Show only topics matching a pattern. `*` can be used as wildcard, for example `vscp/*/temperature`.
- **Filter messages** (right field) - A comma separated list of conditions that all must match
  - Plain text - Matches messages containing the text (topic, payload, format etc).
  - `qos=n` - Matches messages with QoS `n`.
  - `retain=true` / `retain=false` - Matches retained/not retained messages.
  - `topic=pattern` - Matches the topic against a pattern (`*` wildcard, the pattern may be quoted).

  Example: `topic=vscp/*, retain=false, temperature`

## Saving data

Press `Save selected...` to write data to text files. Two save dialogs are shown in turn:

1. The first saves all stored messages matching the topic search and message filter, including history hidden from the topic tree, with full topics and untruncated payloads.
2. The second saves the details of the selected message or topic node. For a message the file contains topic, timestamp, format, QoS, retain flag, size, message id, decoded payload and raw payload.

Cancel a dialog to skip that file.

## Publishing

Use the `Publish` group to send a message:

- **Topic** - Topic to publish on.
- **QoS** - QoS for the message.
- **Retain** - Publish as a retained message.
- **Payload** - The payload to send.

Press `Publish` to send the message.

### Saved topics

Topics you publish to often can be kept in the saved topics list to the right in the `Publish` group.

- `Add` - Add the topic in the topic field to the list.
- `Use` - Copy the selected list entry to the topic field. Double-clicking an entry does the same.
- `Clear` - Clear the list.
- `Save...` / `Load...` - Save the list to, or load it from, a JSON or text file.
