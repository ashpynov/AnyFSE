# ⚡ Highlights

* **Github build pipelines**: since this version it will use github build actions to build, verify and publish release outside of my envirounments.

  At first it will help to avoid infection of builds even if my PC will be affected.

  Also it is the first step to use trusted signed artifacts service for open source developers to sign binaries with proper certificate.

* **New way of HomeApp registration**: Registering AnyFSE as a launcher no longer requires installing a temporary certificate. Only developer mode for a few seconds.

  The selected launcher's name and icon are now used for registration. Windows settings will show the launcher's name, and Task Switcher shows its icon instead of AnyFSE's.

# 🚀 New launchers

* Added support for the [Heronite launcher](https://heronite.app/)
* Added support for the [Shift Game Launcher](https://apps.microsoft.com/detail/9PJW4XLWDJLR)

# ✨ Improvements

* **Gamepad Cursor mode for ROG Ally**: Hold the Mode button to temporarily control the mouse with the sticks. Two options are available:

  * **Gamepad Cursor mode:** the left stick moves the cursor, A performs a left click, the Menu button performs a right click, and the right stick scrolls.
  * **Copy Desktop Mode Sticks:** uses the stick mappings from Armoury Crate's Desktop Control Mode profile. Mouse clicks must be assigned in the active profile. This works around Armoury Crate's inability to assign cursor movement to secondary stick actions.

- **Control mode shortcuts and haptic feedback for ROG Ally**: Added keyboard shortcuts to switch between Auto, Gamepad, and Desktop control modes, or cycle through them.

  These shortcuts can be used in Armoury Crate profiles.

  Mode-switching actions can also be assigned to your Ally's system buttons.

  Optional vibration feedback indicates when the control mode changes.

* **Alternative way to filter ArmouryCrate Service buttons**: less intrusive and potentioally more stable.

* Better handling Exit Xbox mode on launcher switching for Steam and Playnite

* **Improved video keep topmost while playback**: New way to keep video splash on top while playback.

* **Early close logon screen**: Notify system to hide logon screen as soon as AnyFSE executed to see splash or launcher early

* **Disable game bar handle of Guide button in Xbox mode**: Added option to disable Guide button in Xbox mode to open Game Bar to avoid conflict with launchers.

* **Better handling of launcher switching**: Allows to switch Fullscreen / Desktop modes for Steam and Playnite launchers without exiting XBOX Mode.

* Pure black starting logo background to respect OLED screens, improved icons and its rendering.

# 🪲 Fixes

* **Support for the XBOX Layout option**: on non-Xbox ROG Ally models with this layout a long press of the Command Center button can be configured to open Task Switcher instead of sending Ctrl+Alt+Delete.

* Leave full screen experience on home app exit issue (#122)

* Fixed Win+shift+f11 restart when Enter XBOX mode on start disabled (#120)
* Fix github path for update (#119)

* Fixed detection of Steam installation for systems with pre-installed Steam (like OneXPlayer 3)
