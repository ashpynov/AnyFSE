# ACSE filter

The ACSE filter lets AnyFSE handle ASUS system-button commands while ASUS Optimization remains installed.
It suppresses the competing ASUS handling path, allowing Armoury Crate SE and its controller/profile services to remain
available. See [ROG Ally features](rog-ally.md) for user-facing behavior and command assignments.

## Components and interception boundary

| Component | Responsibility |
| --- | --- |
| AnyFSE settings and background listener | Load the user's alternative-button setting, request service changes and publish the current suppression mask. |
| SYSTEM task handler | Reconcile the shared injector service with ASUS Optimization and demand from user configurations. |
| `ACSEFilterInjector` service | Own the global shared-state object, watch ASUS Optimization and load the filter DLL into it. |
| `AnyFSE.ACSEFilterHook.dll` | Redirect the target executable's imported `DeviceIoControl` calls to a selective filter. |
| Shared filter state | Publish a single machine-wide bitmask read by the hook on each matching call. |

Windows `DeviceIoControl` sends a device-specific request to a driver and returns its response. ASUS Optimization uses
it to issue ATK/WMI requests, including the `DEVS` operation for ASUS HID button commands. These requests participate in
the native Armoury Crate, Command Center, Library and mapping-overlay handling path.

The DLL replaces the `DeviceIoControl` entry in the Import Address Table (IAT) of `AsusOptimization.exe` only. It does not
replace the Windows API globally or patch other loaded modules. Its own import still points to the original API and
serves as the forwarding path. `DllMain` starts a worker that opens shared state and installs the redirection.

The hook checks the control code, request size, method, argument size, device identifier and logical command. Only the
expected synchronous requests with valid output parameters are eligible for suppression. For a suppressed request, it
returns success with zero response bytes without calling the driver, matching the inspected ASUS caller's acceptance of
an empty response. Unmatched requests, asynchronous calls and other input retain the original behavior.

| Logical ASUS command | Filter option | Usual button action | Intended native behavior |
| --- | --- | --- | --- |
| Armoury Crate | `ARMOURY_CRATE` | Press AC. | Open the Armoury Crate interface. |
| Library | `LIBRARY` | Press Library. | Open the configured library/Home experience. |
| Command Center | `COMMAND_CENTER` | Press CC. | Open the ASUS quick-control panel. |
| Show Mapping | `MAPPING_SHOW` | Hold AC. | Show the controller mapping overlay. |
| Hide Mapping | `MAPPING_HIDE` | Release AC after holding it. | Dismiss the mapping overlay. |

These are logical commands, not physical button identities. If Armoury Crate SE assigns a command to another button,
that button produces the filtered command. An unassigned command produces no corresponding action. This distinction is
especially relevant to Xbox Ally/X devices with configurable system-button assignments.

The current AnyFSE integration enables all five options together when alternative button handling is enabled, and writes
a zero mask when it is disabled. The internal bitmask is not exposed as five independent settings.

## Detection and injection

The service locates `AsusOptimization.exe` by process-name enumeration. It checks the target's loaded modules first to
avoid loading the hook twice. The DLL path is resolved beside the injector executable in the shared installation.

For a new target process, the injector opens it with the rights needed to load the DLL, writes the DLL path into target
memory and starts a remote thread at `LoadLibraryW`. It waits for the loader operation and verifies that the module is
present. DLL presence confirms loading; hook initialization runs separately inside the target. Debug privilege is enabled
only while obtaining the injection handle, and that handle is closed after the attempt.

After loading, the watcher keeps only a synchronization handle and waits for target exit or service stop. When ASUS
Optimization exits, detection resumes and the replacement process is injected. Missing processes and failed attempts are
retried with a delay rather than continuously polled. The watcher runs in power-efficiency mode.

```mermaid
sequenceDiagram
    participant User as Settings / user helper
    participant Service as Injector service
    participant State as Shared filter mask
    participant ASUS as ASUS Optimization
    participant Hook as Hook DLL
    User->>Service: Reconcile shared service
    Service->>State: Create/open shared mask
    User->>State: Publish suppression mask
    Service->>ASUS: Detect process and load DLL if absent
    ASUS->>Hook: Initialize DLL worker
    Hook->>ASUS: Replace executable's DeviceIoControl import
    ASUS->>Hook: Driver request
    Hook->>State: Read current suppression mask
    alt Selected ASUS button command
        Hook-->>ASUS: Success, empty response
    else Other request
        Hook->>Hook: Forward to original DeviceIoControl
        Hook-->>ASUS: Original result
    end
```

## Multiple users: configuration and shared state

Each user stores alternative handling in their own AnyFSE JSON configuration. Saving settings asks the SYSTEM helper to
reconcile service demand, publishes that user's enabled/disabled mask and reloads or starts their session listener.
The user task also applies configuration at logon or console connection.

Before removing an installed injector on a disable request, the SYSTEM helper enumerates Windows profiles and checks
recognized AnyFSE base-package configurations for an enabled alternative-button setting. Another user's enabled setting
keeps the service installed. Unreadable, malformed or missing configurations do not count as demand.

Service retention and active filtering are separate decisions. The shared memory contains one global mask, not a map of
users or sessions. The hook does not read JSON, identify the foreground user or combine per-user masks. The most recent
successful mask write determines current filtering, even if another user's configuration keeps the service installed.
Simultaneous sessions therefore share the filter state. A newly created mapping starts with filtering off; an existing
mapping retains its mask while another process still owns it.

## Service lifecycle

Service management runs through the SYSTEM helper. The service uses automatic startup and restart-on-failure recovery.
Settings saves and background-start requests reconcile its state as follows:

| Condition | Result |
| --- | --- |
| ASUS Optimization service cannot be queried | Request removal of the injector. |
| Alternative handling requested; ASUS Optimization is running | Create/configure the injector if needed and start it. |
| Alternative handling requested; ASUS Optimization is stopped | Keep/create the injector registration without starting it; stop an already running injector. |
| Alternative handling disabled, but another profile still requests it | Retain the injector and reconcile its running state with ASUS Optimization. |
| No recognized user configuration requests filtering | Stop and delete the injector service. |
| Only Mode cursor support or profile hotkeys are enabled | These features alone do not request the injector. |

A running injector watches process restarts; service-state reconciliation happens when AnyFSE requests it. On an ordinary
injector stop, it restarts ASUS Optimization so the process discards the loaded hook and returns to native handling.
That restart is skipped during Windows shutdown. A zero mask can also disable suppression immediately while leaving the
DLL loaded. Installation/update cleanup removes the injector before replacing files; installation restores a previously
installed injector and reconciles the user's background configuration. Full uninstall removes it with shared integration.

## Implementation references

- [Hook initialization](../src/Ally/ACSEfilter/Hook.cpp), [IAT redirection](../src/Ally/ACSEfilter/IATHook.cpp) and [request filtering](../src/Ally/ACSEfilter/DeviceIoControlFilter.cpp).
- [Filter options](../src/Ally/ACSEfilter/Config.h), [shared state](../src/Ally/ACSEfilter/State.hpp) and [injector lifecycle](../src/Ally/ACSEfilter/Injector.cpp).
- [User-demand reconciliation](../src/App/Task/Task.ACSEInjector.cpp), [service operations](../src/Ally/Services.cpp) and [session input/state updates](../src/Ally/Ally.cpp).
