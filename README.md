# TruckTransPlugin

Automatically switches between Real Automatic and H-Shifter mode in Euro Truck Simulator 2 based on the transmission installed in the current vehicle.

## How it works
The plugin uses SCS telemetry to detect the current truck and its transmission parameters (gear ratios, final drive, retarder steps). It then compares this data against the definitions in `TruckTransPluginSettings.ini` and automatically sets the correct transmission mode (`g_trans`) via the game console. Unknown transmissions are added to the settings file so they can be configured later.

## Features
- Detects the current truck and its transmission using telemetry (gear ratios, final drive, retarder steps)
- Automatically sets `g_trans` to the correct mode (Real Automatic or H-Shifter)
- Supports a custom `TruckTransPluginSettings.ini` for transmission definitions
- Automatically adds unknown transmissions and appends new truck IDs
- Optional manual override hotkey
- Works with both vanilla and modded trucks

## Installation
1. Download the latest release
2. Place `TruckTransPlugin.dll` into your `Euro Truck Simulator 2/bin/win_x64/plugins` folder
3. Place `TruckTransPluginSettings.ini` in the same `plugins` folder
4. Start the game

## Configuration
Edit `TruckTransPluginSettings.ini` to:
- Add or modify transmission definitions
- Set a manual override hotkey (`manualOverride = KP_COMMA`)

## Requirements
- Euro Truck Simulator 2 (x64)
- Developer mode enabled in the game (set `uset g_developer "1"` in config.cfg)
- In-game console enabled (set `uset g_console "1"` in config.cfg)

## Disclaimer
This plugin was developed with significant assistance from Grok (xAI). The core logic, console hook, and transmission matching system were largely written by Grok during collaborative development.
