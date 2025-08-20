# Aimbot Console Application

A Windows console application that implements aimbot functionality for Android emulators.

## Features

- **Auto-start**: Aimbot activates automatically when the application starts
- **Real-time console interface**: Shows current status, connected process, and player count
- **Multiple target bones**: Neck, Left/Right Neck, Left/Right Shoulder
- **Bot filtering**: Option to ignore bot players
- **Knocked player filtering**: Option to ignore knocked players
- **Live controls**: Change settings without restarting

## Supported Emulators

- BlueStacks (HD-Player.exe)
- MEmu (MEmuHeadless.exe)
- LDPlayer (LdVBoxHeadless.exe)
- NoxPlayer (Nox.exe)
- Generic Android Process (AndroidProcess.exe)

## Controls

| Key | Action |
|-----|--------|
| `SPACE` | Toggle Aimbot ON/OFF |
| `1-5` | Change target bone (1=Neck, 2=Left Neck, 3=Right Neck, 4=Left Shoulder, 5=Right Shoulder) |
| `K` | Toggle ignore knocked players |
| `B` | Toggle ignore bot players |
| `R` | Restart aimbot (re-scan for targets) |
| `Q` | Quit application |

## Building

### Requirements
- Windows 10/11
- Visual Studio 2019/2022 with C++ support
- Or Visual Studio Build Tools

### Compilation
1. Run `build.bat` to compile automatically
2. Or manually compile with:
```bash
cl /EHsc /O2 /MT aimbot_console.cpp /Fe:aimbot_console.exe user32.lib kernel32.lib psapi.lib d3d11.lib
```

## Usage

1. Start your Android emulator
2. Launch the game
3. Run `aimbot_console.exe`
4. The aimbot will automatically start and scan for targets
5. Use the console controls to adjust settings

## Status Display

The console shows:
- **Status**: Whether aimbot is active or inactive
- **Process**: Connection status to emulator
- **Players Alive**: Current count of alive players being tracked
- **Target Bone**: Currently selected target bone
- **Settings**: Current ignore settings for knocked players and bots

## Technical Details

- Uses memory pattern scanning to locate game entities
- Monitors player states (alive, knocked, dead)
- Swaps head/chest coordinates based on player status
- Multi-threaded entity monitoring
- Safe memory access with proper error handling

## Important Notes

- **Educational Purpose**: This code is for educational and research purposes only
- **Administrator Rights**: May require running as administrator for memory access
- **Antivirus**: Some antivirus software may flag this as suspicious due to memory manipulation
- **Game Detection**: Use at your own risk - this may be detected by anti-cheat systems

## Disclaimer

This software is provided for educational purposes only. The authors are not responsible for any misuse or consequences resulting from the use of this software. Use responsibly and in accordance with applicable laws and terms of service.