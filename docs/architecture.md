# Architecture

AnyFSE connects Windows Gaming Full Screen Experience (FSE, or Xbox Mode) to a user-selected launcher.
Windows activates AnyFSE as the gaming Home App; AnyFSE starts or focuses the launcher and coordinates its lifecycle with FSE.
It is a native C++17 application built on Win32, COM and Windows Runtime APIs.

See [installation and user data](structure.md) for the deployment model and [build and release](build.md) for development tooling.
The [ROG Ally guide](rog-ally.md) covers button commands, Mode cursor control and profiles;
the [ACSE filter](acse-filter.md) describes ASUS Optimization interception and service management.
Repository contribution and agent rules live in [AGENTS.md](../AGENTS.md).

## Executable components

| Component | Responsibility | Main interactions |
| --- | --- | --- |
| `AnyFSE.exe` | Home App activation, launcher lifecycle, splash presentation and FSE transitions. Also hosts background and scheduled-task modes. | Windows gaming APIs, launchers, UI library and helper tasks. |
| `AnyFSE.UI.dll` | Settings and the shared installation, registration and removal wizards. Loaded on demand. | Configuration, launcher discovery, package registration and operation callbacks supplied by the host. |
| `AnyFSE.Installer.<version>.exe` | Deploys or updates shared files and prepares machine integration and user registration. | Embedded ZIP payload, shared wizard UI, uninstaller and Task Scheduler. |
| `unins000.exe` | Removes the current user's registration or the shared installation; supports replacement during updates. | Package deployment, helper tasks, running processes and deferred file cleanup. |
| `AnyFSE.ACSEFilterInjector.exe` | Optional Windows service for ASUS button filtering. Loads the hook into ASUS Optimization and handles target restarts. | ASUS Optimization, hook DLL and shared filter state. |
| `AnyFSE.ACSEFilterHook.dll` | Filters selected device-control reports inside ASUS Optimization to avoid competing button actions. | Injector service and shared filter state. |

The Home App, background listener and task handlers are execution modes of the same EXE. The listener runs in a user session
when configured features need it. The optional ASUS injector is a separate Windows service.

```mermaid
flowchart TD
    Windows[Windows FSE / Home App activation] --> App[AnyFSE.exe]
    App --> Launcher[Selected launcher]
    App --> UI[AnyFSE.UI.dll]
    UI --> Config[User configuration]
    UI --> Registration[User package / Home App registration]
    App --> Tasks[Scheduled helper tasks]
    Tasks --> Handlers[AnyFSE.exe task handlers]
    Handlers --> Approved[Protected launch approvals]
    Approved --> Launcher
    Listener[AnyFSE.exe background listener] --> Actions[Hotkeys / Ally actions / FSE callbacks]
    Tasks --> Injector[Optional ASUS injector service]
    Injector --> Hook[Hook in ASUS Optimization]
    Listener --> State[Shared filter state]
    Hook --> State
```

## Source modules

| Directory | Responsibility |
| --- | --- |
| [`src/App`](../src/App) | Entry-point dispatch, FSE integration, launcher start/detection/focus, splash and video, exit handling and Jump List integration. `Task` contains helper handlers. |
| [`src/AppSettings`](../src/AppSettings) | Settings dialog and pages, launcher discovery, controller navigation and approval-aware editing. |
| [`src/Configuration`](../src/Configuration) | JSON persistence, launcher definitions/defaults and protected approval of elevated application launches. |
| [`src/Installer`](../src/Installer) | Installation, updates, removal, per-user registration, task registration and the shared wizard contract. |
| [`src/Ally`](../src/Ally) | Background input handling, button actions, controller profiles, haptics and ASUS service integration. `ACSEfilter` implements the injector and hook. |
| [`src/FluentDesign`](../src/FluentDesign) | Shared Win32 UI controls, layout, themes and DPI handling used by settings and wizards. |
| [`src/Tools`](../src/Tools) | Shared Windows integration: COM ownership, registry, processes, windows, paths, packages, resource indexing, localization and task invocation. |
| [`src/Logging`](../src/Logging) | Logging levels, output and logger management; crash-dump support is in Tools. |
| [`src/Updater`](../src/Updater) | Asynchronous release checks, installer download and update coordination with UI notifications. |
| [`localization`](../localization) | UI translation dictionaries, with English as the fallback. |

## Activation and launcher lifecycle

The entry point dispatches helper requests and registration before normal application initialization. Other modes cover
settings, direct launcher/startup-app execution, the background listener and entry into FSE. These modes allow Windows,
the UI and scheduled tasks to reuse the same runtime without opening the Home App flow for every operation.

Normal activation loads user settings and launcher defaults, checks Windows API availability and prepares localization
and shell integration. An unconfigured or unavailable launcher leads to settings. An existing launcher is focused rather
than started again; detection accounts for minimized windows, tray behavior and launcher-specific activation mechanisms.

For a new FSE session, AnyFSE runs configured startup applications and starts the launcher. The splash masks the transition
and can defer launcher startup until its video finishes. Exit handling tracks the launcher and FSE state, including launcher
restarts and the option to leave FSE when the Home App closes. Launcher callbacks provide integration points for startup,
restart and Xbox Mode changes, such as GeForce NOW's window-style adjustment.

## Settings and runtime state

`Config` holds process-local settings loaded from the user's JSON file. Launcher definitions supply process/window detection
rules and lifecycle callbacks; settings discovery finds installed candidates. The UI saves the chosen configuration,
updates Home App registration when required and notifies the background listener to reload its settings.

The background listener owns a hidden message window for input and reload notifications. It handles global hotkeys,
supported ROG Ally HID events, controller profiles and configured FSE-change callbacks. It starts only when needed and
checks for an existing listener in the session.

The updater performs network work asynchronously and reports state to subscribers through window messages. It discovers
releases, selects the versioned installer and delegates installation to that executable. Update scheduling and notifications
are user settings; release locations are defined in the source.

## Privileged operations and launch approvals

The installer provisions two shared scheduled tasks. `Tools::Elevated` submits a named operation, and `App::Task` dispatches
it to a registered handler in a separate AnyFSE process. Requests use a completion event and the scheduler's exit result;
queued execution and timeouts are handled by the caller. User operations target the calling session, while machine
operations use the SYSTEM helper. See [task contexts](structure.md#shared-helper-tasks).

Ordinary preferences remain in user-writable JSON. Approval for elevated launcher and startup-app commands is stored
separately under a protected HKLM registry branch, scoped by user identity. Adding or changing an approved executable
or its arguments requires a UAC-approved save. Removing approvals uses a helper operation that can only revoke existing
entries. Elevated launch handlers check the requested command against the protected record before starting a process.
Editing the JSON file alone therefore does not approve a new elevated command.

## UI and deployment boundary

The UI library exposes an entry point for settings and registration, plus a wizard interface shared by the installer and
uninstaller. Hosts supply operation callbacks and receive progress/results; the dialog owns presentation and language
selection. Silent operations bypass the wizard. Keeping this boundary explicit lets installation and runtime share UI
without moving deployment policy into controls.

Package registration uses shared helpers for manifests, symbolic links and Windows deployment. Resource indexes and
launcher logos are generated at registration time, so changing a user's launcher does not require rebuilding binaries.
