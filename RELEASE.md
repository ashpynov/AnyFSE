# ⚡ Highlights

- I'm proud that AnyFSE has received support from [SignPath Foundation](https://signpath.org/).

  AnyFSE binaries are now signed with a SignPath Foundation certificate, and the project complies with the foundation's [terms for open source projects](https://signpath.org/terms).

  Thank you for supporting the project!

- **Support for multiple Windows users:** Reworked the application and installation process so each user can have their own settings and Home App selection. Non-administrator accounts are now supported, with some limitations. Installation and system-wide changes still require administrator approval.

# 🚀 New launchers

- Added support for [NVIDIA GeForce NOW](https://www.nvidia.com/en-us/geforce-now/download/). Its window automatically switches to borderless mode in Xbox Mode and returns to a windowed style when you leave Xbox Mode.

# ✨ Improvements

- **Added protection against privilege escalation**: settings and the list of applications to launch as administrator are now stored in a protected registry location, making it harder for attackers to launch escalated applications through AnyFSE.

- Added German and Spanish translations.

- Added a little animated splash when configuring the selected launcher as your Home App.

- Improved focus handoff to launchers in Xbox Mode, including Steam Big Picture, both after the splash video and when returning to an already running launcher.

- The ASUS button filter service is now removed when no user needs button filtering, or when ASUS Optimization is not installed.

- Added support for reacting to Xbox Mode changes, currently used by GeForce NOW to switch window styles. Suggestions for other actions are welcome!

# 🪲 Fixes

- Fixed the settings page unexpectedly scrolling after closing a dropdown menu.

- Switching the interface language now preserves pending launcher edits without applying launcher settings.

- Fixed Xbox Mode closing automatically when starting the BigBox launcher (#125).

# 🔏 Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).
