import java.util.Properties

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// Signing of the release build: put keystore.properties next to this
// project's settings.gradle.kts (see README.md). Without it the release
// build is not signed.
val keystoreFile = rootProject.file("keystore.properties")

android {
    namespace = "{{APP_ID}}"
    compileSdk = 35

    defaultConfig {
        applicationId = "{{APP_ID}}"
        minSdk = 26
        targetSdk = 35
        versionCode = {{VERSION_CODE}}
        versionName = "{{VERSION_NAME}}"
    }

    signingConfigs {
        if (keystoreFile.exists()) {
            create("release") {
                val p = Properties()
                keystoreFile.inputStream().use { p.load(it) }
                storeFile = rootProject.file(p.getProperty("storeFile"))
                storePassword = p.getProperty("storePassword")
                keyAlias = p.getProperty("keyAlias")
                keyPassword = p.getProperty("keyPassword")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            if (keystoreFile.exists()) {
                signingConfig = signingConfigs.getByName("release")
            }
        }
    }

    // The interface: the www folder next to the android folder
    sourceSets {
        getByName("main") {
            assets.setSrcDirs(listOf("../../www"))
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation("androidx.webkit:webkit:1.12.1")
}
