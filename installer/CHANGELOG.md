# FaTrainer launcher changelog

## 3.0

- New: FaTrainer Visuals, a second launcher for Windows and Linux with only the Visuals Version of the trainer: every version that has one, beta builds and Remove from game. It updates itself and has its own shortcut.
- With Visuals only ticked, the version list shows only the versions that have a Visuals Version.
- Fixed: Play and Close Dying Light also closed a second copy of the game running from another folder (another Steam account's library). The launcher now only counts the Dying Light in the folder it installs into.
- Fixed: on Linux, an app menu shortcut added by an older launcher kept the old orange icon. The launcher puts the current icon there when it starts.
- New: Show beta builds on the Changelog tab. Unticked, the changelog lists only the final versions, and each final lists everything new and every fix from its beta builds. Tick it to see every beta build too. The launcher remembers your choice.

## 2.5

- New: Start Cheat Engine. Tick it and Play also starts Cheat Engine 7.7 with the game, inside the game's own Proton prefix on Linux, and it attaches to Dying Light by itself, also after a restart. FaTrainer downloads the official installer in the background, checks it and installs it the first time the game starts. Cheat Engine closes when the game closes.

## 2.4

- New: FaTrainer notices when Dying Light is running. Restart with FaTrainer closes the game and starts it again with the trainer, Close Dying Light only closes it.

## 2.3

- New: Visuals only. Tick it and Play installs the Visuals Version of the trainer instead: only the UV light, Night Hunter glow, HUD colors and texts, no cheats, no internet connection, and it also runs when you start the game from Steam. Untick it to get the full trainer back. The Visuals Version comes with FaTrainer 2.5 and the 2.5 beta builds.

## 2.2

- Play starts the game through Steam's command line (`steam -applaunch`), so Steam no longer shows its Starting game window.

## 2.1

- The version list is back: pick an older version and press Play. Play turns on Use older versions so it keeps working in game.
- FaTrainer opens in the center of the screen, not of the space next to a taskbar or panel.

## 2.0

- The installer is now the FaTrainer launcher. Press Play: it installs or updates the trainer and starts Dying Light with it.
- Starting Dying Light from Steam plays the normal game without the trainer, so you can play with or without it.
- New: shortcut card on Windows (desktop and Start menu) and Linux, named FaTrainer.
- The version list and Use older versions are gone; Play always uses the newest version, or the beta with Beta builds.

## 1.5

- The changelog shows the name of every trainer version, like 2.3 Keybind Update, under its number.

## 1.4

- New: Launch Dying Light button next to Install, starts the game through Steam. Starting it from Steam works the same.
- Fixed: the version list was cut off at its rounded edges.

## 1.3

- New: announcements. When there is news, like a new version or a known problem, the installer shows it once in a dialog when it opens.

## 1.2

- Fixed: ticking Use older versions or Beta builds did not show the tick, so the boxes looked like they could not be checked.

## 1.1

- When a newer installer is out, the installer now updates itself right away when it opens; it installs nothing else until it is up to date.
- New: Beta builds. Tick it to also get the beta build, the version being worked on right now, open to everyone. It may have bugs, so it is off unless you turn it on.
- The last build of a version is shown by its plain number, like 2.2 after 2.2 b3.

## 1.0

- The installer now has its own version, separate from the trainer it installs.
- New: pick which FaTrainer version to install. Every version is still checked against its own checksum.
- New: Use older versions keeps an older FaTrainer working in game after a newer one is out. The update notice still shows.
- New: the installer checks for a newer installer and updates itself: press Update the installer, it checks the download against its checksum and restarts.
- New: the installer opens centered on the screen you are working on.
- New: the Windows installer has its own title bar in the FaTrainer style, with minimize, maximize and close. You can still drag it, snap it and resize it from the edges.
- New: on Linux the installer opens as a floating window, also in tiling window managers like Hyprland, Sway and i3.
- New: on Linux the installer can add itself to your app menu, so you can search for FaTrainer Installer.
