# AC7 Solo TDM

[简体中文](../README.md) · [Test record](Testing.md) · [MITNC-1.0](../LICENSE)

Play local 4v4 Team Death Match in the Steam edition of ACE COMBAT 7. Fly with three AI wingmen against four opponents. Use the game's multiplayer lobby, hangar, aircraft sets and debriefing screens, then take off again from the same room.

**Experimental Windows x64 build 445 for standalone play.** Matches can update your actual save and unlock Steam achievements. Back up your progress first. Public matchmaking was not tested. Disable the mod and its dedicated loader before playing online.

## Setup

1. Use a separate [PM-UE4SS-ZR1903 setup for AC7](https://www.moddb.com/downloads/unreal-engine-scripting-system-ac7) with no other active mods. Preserve existing loader files and settings. The tested profile uses `EnableDumping = 1` and `FullMemoryDump = 0` in `ue4ss\UE4SS-settings.ini`. Never publish crash dumps or logs containing account data.
2. Install Visual Studio 2022 with Desktop development with C++, the Windows SDK, the .NET Framework 4.x x64 compiler and 64-bit Python. From the repository root, run the following commands in PowerShell. Set the game path to the folder containing Ace7Game.exe. Keep it short and ASCII-only.

```powershell
python -m pip install --only-binary=:all: --target .deps capstone==5.0.6
.\build.cmd
$game = 'D:\SteamLibrary\steamapps\common\ACE COMBAT 7'
.\Install.ps1 -GameDirectory $game -CheckOnly
.\Install.ps1 -GameDirectory $game
```

3. Installation checks the exact game and loader builds, then verifies a backup before creating `ue4ss\Mods\SoloTDM`. The installer requires one local save and refuses to overwrite an existing installation. It creates an empty `enabled.txt`. If your loader uses a mods list, check for a single `SoloTDM : 1` entry. Keep backups under `%LOCALAPPDATA%\AC7SoloTDM\backups` private.

## Play

- Launch through Steam. Use **F6** at the title or main menu. Leave the room set to eight-player Team Death Match.
- **F5** opens the hangar. Select **SORTIE** and press **Enter**, or use **F6** in the lobby. Confirm an aircraft set during the countdown.
- **F8** opens Bot setup. Use the arrows to edit, **F5** to change seats, **Enter** to toggle parts and **F6** to save. **Esc** cancels. Press **F8** inside the editor for seven balanced random seats. Some custom UI text is in Chinese.
- Balanced random favors air combat and targets a team COST gap within 5% of the cheaper team. The final roll uses your confirmed loadout. Unrestricted random, fixed and copy-player slots can increase the gap.
- Finish the debrief and allow time for a save checkpoint. The same lobby becomes interactive again. If the stock ready count reads zero, **F6** still works once all eight seats are present. If recovery fails, a separate restart prompt appears. **F4** in the local lobby returns to the regular menu via a Steam restart.

Close the game before updating or removing the mod. Move the entire SoloTDM folder outside Mods. Preserve Runtime/roster.ini and Runtime/round.ini for upgrades. To return to a clean online installation, also disable the dedicated loader according to its instructions.

The original mod code and documentation are source-available under [MITNC-1.0](../LICENSE). The game, its assets and third-party dependencies remain subject to their respective owners' terms. This is an unofficial fan project.
