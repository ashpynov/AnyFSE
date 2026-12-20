# ROG Ally features

AnyFSE provides alternative ASUS system-command handling, temporary cursor control while holding Mode, and ASUS control
profile selection. These features run in the user's background listener and can operate outside Xbox Mode. Settings appear
when a supported ASUS HID interface is detected; the device family determines the available system-button controls.

See the [ACSE filter](acse-filter.md) for coexistence with ASUS Optimization and the [architecture overview](architecture.md)
for the background process and helper-task model.

## Commands and physical button assignments

AnyFSE reacts to logical ASUS HID commands: Armoury Crate (AC), Command Center (CC), Library, Show Mapping and Mode.
It does not identify a physical button independently of the command assigned to it in Armoury Crate SE.

The UI uses the usual device layout: on original ROG Ally/Ally X it offers Armoury Crate press/hold and Command Center
press; on Xbox Ally devices it offers the left Armoury Crate action and right Library action. Mode combinations provide
a second set of actions. Internally, device-family mappings translate the reported commands to these configured actions.

On Xbox Ally X in particular, check the Armoury Crate SE assignments before relying on those button labels. Moving AC,
CC, Library or Show Mapping to another button moves the event AnyFSE receives and the command the filter suppresses.
Removing an assignment can remove the expected event entirely. A changed assignment can therefore make a UI-labelled
press/hold action occur on a different physical button, or not occur. AnyFSE does not restore the default ASUS assignments.

Mode is likewise a reported modifier action, usually assigned to a rear M1/M2 paddle. The cursor feature and Mode+ actions
need that Mode event; an arbitrary keyboard shortcut or another paddle assignment is not equivalent.

## Alternative system-command handling

Enabling alternative handling dispatches configured actions from the background listener. Choices include the Home App,
settings, task switching, Game Bar, Armoury Crate/Command Center, Steam overlays, on-screen keyboard and profile selection.
Ordinary and Mode-modified actions are configured separately. The original Ally layout also exposes the Armoury Crate
hold action, corresponding to the mapping-display command.

ASUS Optimization can receive the same commands and execute its native actions alongside AnyFSE. When that service is
present, AnyFSE uses the optional [ACSE filter service](acse-filter.md) to suppress the competing command path. Filtering
lets the ASUS software remain installed for profiles and other controller features. Suppression follows logical command
assignments, so changing those assignments also changes which physical inputs it affects.

## Hold Mode to control the cursor

This setting temporarily changes the controller's MCU mapping while Mode is held. It is independent of alternative
system-command handling: cursor support alone can start HID listening without enabling command suppression.
If either stick already controls the mouse in the current mapping, AnyFSE leaves that mapping in place.

| Option | Behavior | Dependencies |
| --- | --- | --- |
| Disabled | No temporary cursor mapping. Mode can still modify configured system-command actions. | None beyond the relevant button handling. |
| Copy Desktop Mode Sticks | Copy both stick mappings from the user's ASUS Desktop profile; at least one must control the cursor. | Armoury Crate SE profile data/templates and a working ASUS controller setup. |
| Gamepad Cursor mode | Apply AnyFSE's predefined cursor, wheel and click mappings. | Supported HID/MCU access; no Desktop profile file is needed to construct the mapping. |

### Copy Desktop Mode Sticks

The profile reader resolves the current user's Desktop profile, including its selected template or a system-template
fallback. It reads the stick definitions rather than importing a whole Desktop button profile. Both sticks are copied,
so cursor and scrolling behavior follow the Desktop configuration. If the profile cannot be loaded or neither stick maps
to the cursor, AnyFSE does not apply the temporary mapping.

Keep the ASUS/Armoury Crate SE controller and profile services available for the supported Desktop-profile workflow.
AnyFSE consumes their profile files and templates; it does not replace the software that creates and maintains them.
The copy operation itself reads files and writes the MCU directly, rather than asking a service to switch the whole profile.

### Gamepad Cursor mode

| Control | Temporary action |
| --- | --- |
| Left stick | Move the cursor. |
| Right stick | Scroll. |
| A | Left click. |
| B | Escape. |
| Menu | Right click. |

Scrolling normally uses two temporarily reserved keyboard hotkeys translated into mouse-wheel input by the listener.
If two keys cannot be reserved, the mapping falls back to MCU mouse-wheel actions. This mode constructs its own stick
and click mappings rather than loading the ASUS Desktop profile.

### Applying and restoring mappings

Both modes snapshot the active MCU mapping, copy secondary button actions into the temporary primary layer and apply
their stick changes; Gamepad Cursor additionally overrides the controls listed above. Device access uses ASUS-compatible
mutexes to coordinate mapping writes, and the result is read back for verification.

Releasing Mode restores the snapshot only if the current mapping still matches the temporary state AnyFSE recorded.
If another program or a profile change has replaced it, restoration is skipped to preserve that newer mapping. Device
loss discards the snapshot rather than applying it to a reconnected controller. Settings changes and listener shutdown
also attempt restoration; failed reads/writes can defer recovery while the listener retains its snapshot.

## Control profile selection

AnyFSE can select Auto, Gamepad or Desktop, toggle Gamepad/Desktop, or cycle the modes. Selection can be assigned to
system-command actions or enabled through a separate set of global keyboard hotkeys. Optional vibration indicates the
requested change: one pulse for Gamepad, two for Desktop and three for Auto.

Profile selection writes the current user's ASUS profile-control registry state and updates the related GameInput mouse
state. The ASUS/Armoury Crate SE services must remain installed and running to observe and apply the requested profile;
AnyFSE does not implement a replacement profile service. Switching is ignored while GameInput reports active mouse mode.
The vibration signals the request, rather than confirmation that the ASUS service applied it.

This differs from temporary Mode cursor control: profile selection delegates a persistent control-mode change to the
ASUS stack, while Mode cursor control writes a temporary MCU mapping and restores it on release. The ACSE filter targets
the conflicting system commands and allows the ASUS profile stack to remain available.

## Configuration and dependencies

| Feature | AnyFSE requirement | ASUS requirement |
| --- | --- | --- |
| Alternative AC/CC/Library actions | Alternative handling and session listener enabled. | The expected logical commands must be assigned. If ASUS Optimization handles them too, use the filter. |
| Mode+ actions | Alternative handling plus a reported Mode modifier. | Assign Mode and the intended system commands in the ASUS controller setup. |
| Copy Desktop cursor mode | Cursor option and session HID listener. | Valid Desktop profile/templates; retain the ASUS controller/profile services. |
| Predefined cursor mode | Cursor option and session HID listener. | Working supported controller interface and Mode assignment; no Desktop profile parsing. |
| Auto/Gamepad/Desktop selection | A profile action or profile hotkeys; optional haptics. | Running ASUS/Armoury Crate SE profile services. |

AnyFSE stores choices per Windows user. The listener reloads them after settings are saved. ASUS controller hardware and
the filter's current suppression mask are shared resources; see [multi-user filtering](acse-filter.md#multiple-users-configuration-and-shared-state)
for service retention and concurrent-session behavior.

## Implementation references

- [Settings and option labels](../src/AppSettings/SettingsPages/AllyHidPage.cpp), [input dispatch](../src/Ally/Ally.cpp) and [available actions](../src/Ally/Handlers.cpp).
- [Temporary cursor mappings](../src/Ally/Controller.cpp), [MCU access](../src/Ally/Hid.cpp) and [ASUS profile loading](../src/Ally/ProfileParser.cpp).
- [Control profile requests](../src/Ally/Profile.cpp), [haptic feedback](../src/Ally/Haptic.cpp) and [ASUS service integration](../src/Ally/Services.cpp).
