<div align="center">
  <img src="logo.png" alt="ChokeGuard Logo" width="128" height="128">
  <h1>ChokeGuard</h1>
  <p>A sleek, zero-bloat anti-tilt & late-run choke monitor for <strong>Geometry Dash</strong> (Geode SDK).</p>
</div>

---

## Overview

**ChokeGuard** helps keep you focused during intense sessions by quietly tracking consecutive high-percentage deaths (*chokes*) without cluttering your screen with intrusive overlays. Once your configured choke limit is reached, it notifies you to take a quick breather and optionally attenuates background music volume until your focus resets.

## Features

- **Consecutive Choke Tracking:** Monitors repeated deaths above your chosen percentage threshold (default: `80%+`).
- **Native Pause Status:** Displays a subtle, low-opacity session counter (`ChokeGuard: X/Y chokes`) and live cooldown timer directly in `PauseLayer`.
- **Quick Settings Access:** Adds a native GD gear button inside the pause menu's right button bar for instant configuration.
- **Practice & StartPos Filtering:** Option to ignore practice and test runs so only real attempts count.
- **Optional Audio Attenuation:** Automatically lowers FMOD background music volume by 30% upon hitting the choke threshold and restores it cleanly after cooldown or level completion.

## Configuration

To configure **ChokeGuard**, open the **Geode** menu in-game, locate **ChokeGuard** in your installed mods list, press **View**, and tap the **Settings (gear) icon** at the bottom—or press the quick-settings gear button directly inside `PauseLayer`:

| Setting | Default | Description |
| :--- | :---: | :--- |
| **Enable ChokeGuard** | `ON` | Master toggle for the mod. |
| **Choke Threshold (%)** | `80%` | Minimum percentage required for a death to count as a choke (`50%–99%`). |
| **Consecutive Choke Limit** | `3` | Number of consecutive chokes before triggering an alert (`1–15`). |
| **Ignore Practice & StartPos** | `ON` | Prevents Practice Mode and StartPos runs from incrementing the counter. |
| **Attenuate Music on Threshold** | `OFF` | Reduces background music volume by 30% while in cooldown. |
| **Reset Cooldown (Seconds)** | `30s` | Time spent paused before resetting the choke counter to `0` (`10s–120s`). |
| **Alert Notification Text** | *"Choke limit reached..."* | Custom message shown in the Geode notification toast. |

## Building from Source

This repository uses GitHub Actions (`geode-sdk/build-geode-mod`) to automatically compile cross-platform `.geode` binaries for **Geometry Dash 2.2091** and **Geode SDK v6**.

1. Navigate to the **[Actions](../../actions)** tab in this repository.
2. Select the latest successful workflow run.
3. Download the `.geode` artifact matching your platform (Windows, Android64, macOS, or iOS).
