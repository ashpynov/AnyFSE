<h1 align="center"><img src="media\icons\AnyFSE.svg" alt="" width="44" height="51" align="absmiddle" /> AnyFSE
</h1>

<p align="center">
  <a href="https://github.com/ashpynov/AnyFSE"><img alt="GitHub stars"
         src="https://img.shields.io/github/stars/ashpynov/AnyFSE?style=flat&logo=github&color=yellow" /></a>
  <a href="https://github.com/ashpynov/AnyFSE/releases/latest"><img alt="Latest release"
          src="https://img.shields.io/github/v/release/ashpynov/AnyFSE?label=Latest%20version&logo=github" /></a>
  <a href="https://github.com/ashpynov/AnyFSE/releases"><img alt="Downloads"
         src="https://img.shields.io/github/downloads/ashpynov/AnyFSE/total?color=2B8CA8&logo=github&label=downloads" /></a>
  <a href="LICENSE"><img alt="License: MIT"
         src="https://img.shields.io/github/license/ashpynov/AnyFSE"/></a>
  <a href="https://discord.gg/hnVwuTzDmk" ><img alt="Discord" src="https://img.shields.io/discord/1429507025485824145?style=social&logo=discord&label=discord" /></a>
</p>

<p align="center">
  Your favorite launcher. Your XBOX Mode.
</p>

<p align="center">
    <a href="https://apps.microsoft.com/detail/XPFM6KZ5SD704G?referrer=appbadge&mode=full"><img alt="Get it from Microsoft Store" height="45"
        src="https://get.microsoft.com/images/en-us%20dark.svg" /></a>
    <a href="https://github.com/ashpynov/AnyFSE/releases/latest"><img alt="Get it on GitHub" height="45"
        src="https://raw.githubusercontent.com/rubenpgrady/get-it-on-github/refs/heads/main/get-it-on-github.png" /></a>
</p>

---

AnyFSE lets you make your favorite launcher the Home App for Xbox Mode on modern Windows.

Select Playnite, Steam Big Picture, LaunchBox, and other supported launchers as Home App for the new Full Screen Experience.

AnyFSE is a tiny, lightweight app that runs only at launch, keeping memory usage minimal and startup fast and seamless.

## 🙏 Kudos

- Way how to create home app was inspired by @driver1998 work [FullScreenExperienceShell](https://github.com/driver1998/FullScreenExperienceShell). Also thanks to discord user 'silicon' who show me that project.
- Handling of ASUS Rog Ally buttons inspired by such projects like [Handheld Companion](https://github.com/Valkirie/HandheldCompanion) and [g-helper](https://github.com/seerge/g-helper).
- Discord users 'Marecki' and 'TwoTracks' who helped me to design and test such features like Xbox Ally support and Steam buttons mapping.
- All users submitted me Localization files.

## 🔏 Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

## 🚀 Supported Launchers

- [Playnite Fullscreen & Desktop](https://playnite.link)
- [Steam Big Picture & Desktop](https://store.steampowered.com/about/)
- [Heronite](https://heronite.app/)
- [LaunchBox BigBox](https://www.launchbox-app.com/download)
- [One Game Launcher](https://ogl.app/)
- [Shift Game Launcher](https://apps.microsoft.com/detail/9PJW4XLWDJLR)
- [RetroBat](https://www.retrobat.org/download/)
- [Armoury Crate SE](https://armoury-crate.com/#download)
- [Kodi](https://kodi.tv/)
- [Razer Cortex](https://www.razer.com/cortex)
- [NVIDIA GeForce NOW](https://www.nvidia.com/en-us/geforce-now/download/)

## ✨ Additional Features

- Ability to use a custom executable or other installed native Gaming Home application.
- Option to run the selected launcher as administrator.
- Ability to navigate to download pages of supported launchers.
- User defined video splash during launchers start.
- Custom startup applications in Fullscreen Experience mode, with an option to run each application as administrator.
- Proper handling of Playnite restart in Fullscreen / Desktop modes.
- ASUS ROG Ally buttons "ArmouryCrate", "Command Center", and "Library" re-mapping including "Mode+" combos.
- Gamepad friendly navigation in application Settings dialog

## 🌐 Supported languages

The settings interface supports the following languages:

- English
- French (Français)
- German (Deutsch)
- Italian (Italiano)
- Portuguese (Português Brazil)
- Russian (Русский)
- Spanish (Español)
- Turkish (Türkçe)

Use the language button in Settings to select your preferred language.

## 👷 How it is works

If AnyFSE is selected as home application:

1. Windows starts AnyFSE as fullscreen home application (Fullscreen experience or Xbox mode).
2. AnyFSE read configuration and start launcher selected by user.
3. Show splash screen (text or video).
4. Wait till launcher executed (try to detect it main window).
5. Close splash screen and exit

Same for cases when AnyFSE executed from gamebar.

In case if ASUS ROG Ally buttons remaping is configured it will start second instance as background app that listen such buttons and execute handlers on keypress.

## 🎮 ASUS ROG Ally buttons

On ASUS ROG Ally devices AnyFSE can redefine the dedicated system buttons:

- Armoury Crate
- Command Center / Library

Each button can be assigned to a custom action. AnyFSE also supports combinations with the Mode button, the usual back paddle on ROG Ally devices, so the same physical buttons can have an additional `Mode + button` action.

Armoury Crate SE and the ASUS Optimization service normally receive these button events too. If both AnyFSE and ASUS software handle the same input, the native ASUS action can still be triggered. To avoid this, either uninstall Armoury Crate SE or let AnyFSE filter these inputs before ASUS Optimization handles them.

For this purpose AnyFSE includes the `AnyFSE ACSE Filter Injector` service. The service monitors the ASUS Optimization process and injects a small filter into the device-read path used by that process. The filter only targets the ASUS-specific button reports required for Armoury Crate, Command Center, and Library buttons handling. Other input processing is left untouched.

This component is not in the critical path for normal input, launcher startup, or Full Screen Experience operation. It is enabled only when ASUS ROG Ally button remapping is enabled, and it is designed to make the smallest practical change: suppress the conflicting ASUS button events while allowing the rest of the system and device input stack to continue normally.

### 💉 ACSE Filter and antivirus detection

- ACSE Filter prevents ASUS Optimization from handling selected ROG Ally buttons when AnyFSE remaps them. It monitors `AsusOptimization.exe` and injects `AnyFSE.ACSEFilterHook.dll` into that process.

- Injection uses the traditional `VirtualAllocEx` → `WriteProcessMemory` → `CreateRemoteThread` → `LoadLibraryW` technique. This is legitimate DLL injection, but the same API sequence is widely used by malware and is the most likely reason for an antivirus alert.

- For the short injection window, it enables `SeDebugPrivilege` and opens the target with process-memory and remote-thread permissions. These are strong behavioral indicators for antivirus products even though the privilege is disabled immediately afterward.

- The injector is installed as an automatically started Windows service, watches for ASUS Optimization restarts, and reinjects the DLL when necessary. Service persistence combined with process monitoring and injection can appear suspicious to Defender.

- What is filtered: The hook examines only six-byte HID reports from ASUS devices with vendor ID 0x0B05 and the configured product IDs. It replaces only the configured Armoury Crate, Command Center, and Library button reports with an empty report. Other reads are passed through unchanged

- In the ACSE Filter source, there is no networking, downloading, credential access, keylogging, file encryption, Defender disabling, or arbitrary payload execution. The DLL path is fixed to AnyFSE.ACSEFilterHook.dll beside the injector executable.


## 📃Install and Configure

> [!NOTE]
> AnyFSE is not implement enabling FSE mode support in windows. It is require either supported Handheld device like ASUS ROG Ally or enabling this mode on other devices using "Enabler" tool e.g. [XboxFullscreenExperienceTool](https://github.com/8bit2qubit/XboxFullscreenExperienceTool).

### 📥 How to install

* Download [latest version](https://github.com/ashpynov/AnyFSE/releases/latest)

* Launch `AnyFSE.Installer.<version>.exe`, wait for it to finish

* Open start menu, find AnyFSE and run it you will see aplenty of options to configure.

* Your launcher should be installed additionally. List of supported launchers is in dropdown list.

* After configuration Enter to XBOX Mode via Win+Tab -> XBox Mode and start you launcher in fullscreen expirience.

### 🛠️ How to re-configure

In start menu find AnyFSE application. Press right mouse key and choose 'Configure' task.

## 🎞️ Splash Videos
AnyFSE may show shuffled video as splash during your launcher is loading.

To do this, Create folder 'splash' in data folder (c:\ProgramData\AnyFSE) and put there you favourite mp4 or webm videos. Files will be shuffled each time splash screen is shown.

For sure it will be good idea to suppress native splash screens of launchers, to do so enable custom settings and add startup argument to prevent native splash (for Playnite it is ```--hidesplashscreen``` option).


### Filename control
You can specify custom position of loop via filename. To do this - name should contain additional part before extension like:

```splash.m4000.mp4``` or ```other_splash.5000.webm``` here is ***m4000*** and ***5000*** instructions to
- 'm' or 'M' - mute video during loop
- '4000' and '5000' position in milliseconds from start of video to rewind to during loop.

