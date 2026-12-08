# Build instructions

## Prerequisites

- Visual Studio 2022 with Desktop development with C++, MSVC toolset `v143`, and Windows SDK `10.0.26100.0`.
- Use `.vscode/tasks.json` as the source of truth for build commands, Visual Studio developer environment setup, configuration, and dependencies.

## Local builds and signing

Local application and Debug installer build tasks produce unsigned binaries. Local Release installer build tasks sign
the components and installer using the existing certificate described below.
Build commands and the Visual Studio environment are defined in `.vscode/tasks.json`. The environment wrapper uses
Visual Studio Installer's `vswhere.exe` to locate Visual Studio 2022 with the C++ toolset, supporting both Community
on developer machines and Enterprise on GitHub-hosted runners.

From PowerShell 7, run a configured task with:

```powershell
.\scripts\Invoke-BuildTask.ps1 -Label 'Build AnyFSE Release'
.\scripts\Invoke-BuildTask.ps1 -Label 'Build AnyFSE.Installer'
```

The runner reads the current tasks file, executes dependencies in order, and uses the configured Windows shell.
The installer task builds its runtime dependencies automatically for local builds. CI runs the same task after building
and signing the components, with `BuildProjectReferences=false` in that step's environment.

The existing VS Code task `Build AnyFSE.Installer` enables local signing. `Build AnyFSE.Installer and check with VirusTotal`
depends on this task, so it scans the signed installer. The Debug installer task does not enable signing.

```powershell
.\scripts\Invoke-BuildTask.ps1 -Label 'Build AnyFSE.Installer'
```

The Release installer task selects an existing certificate whose Subject exactly matches `CN=$(AssemblyCompany)`,
using the value of `AssemblyCompany` from `AnyFSE.Version.props` (currently `CN=Artem Shpynov`).
It passes `-property:SELF_SIGN=true` to the Installer project. Without `SELF_SIGN=true`, local signing is disabled.
`scripts/Sign-Files.ps1` searches CurrentUser and LocalMachine stores (including `TrustedPeople`). It requires a valid
end-entity certificate (not a CA), a private key, and the Code Signing EKU (`1.3.6.1.5.5.7.3.3`). If several certificates
match, it selects the latest expiration date, then the latest start date. Ties prefer CurrentUser and sort by store and thumbprint.
No certificate is generated, imported, or deleted. The task builds the runtime components, signs them before creating the
payload ZIP, then builds and signs the installer itself. Other installer versions in the output directory are not signed.
SHA-256 signing and the configured RFC 3161 timestamp service are used. A missing certificate or failed signature stops the build.
The local signing steps are skipped when `GITHUB_ACTIONS=true`; CI continues to use its separate PFX signing jobs.

## GitHub Actions

`.github/workflows/build.yml` runs only when a version tag such as `v0.90.26` is pushed, using `windows-2022`.
Branch pushes, pull requests, and manual dispatch do not start this workflow.

1. `build-binaries`: build all five Release payload binaries, including `unins000.exe`, and upload binaries and symbols.
2. `sign-binaries`: sign the five binaries with the private PFX certificate.
3. `build-installer`: download the prepared binaries and symbols, then create the payload and offline installer without rebuilding
   referenced projects.
4. `sign-installer`: sign the resulting offline installer with the same PFX certificate.
5. `scan-installer`: upload the release installer to VirusTotal and wait for a passing analysis.
6. `publish-release`: publish the scanned installer as a pre-release with notes from `RELEASE.md` and badges.
7. `cleanup-artifacts`: delete all Actions artifacts from the current run after all preceding jobs finish, whether they succeed,
   fail, or are skipped. Published release assets are preserved.

**Certificate signing is mandatory in CI.** Configure both signing secrets before pushing a version tag.
A failed signing job stops the pipeline; unsigned outputs are never used as a fallback.

The workflow uses these temporary Actions artifacts, which are deleted at the end of the run:

- `unsigned-binaries`: the five binaries before any signing.
- `binary-symbols`: runtime PDB files.
- `unsigned-installer`: installer before its own signing, containing signed payload binaries.
- `installer-archives`: payload ZIP containing signed binaries, plus compressed symbols.
- `signed-binaries` and `signed-installer`: produced by the required signing jobs.

Pushing a tag `v<version>` creates build artifacts and publishes a GitHub
pre-release after signing and VirusTotal scanning succeed. CI replaces the checkout's `AssemblyVersion` with the version from the pushed tag;
it does not commit that change back to the repository.

### Release notes and publication

Keep the current release description in the root `RELEASE.md`. The entire file is used as the release notes, without searching
for version sections or comparing its contents with the Git tag.

Leave `AssemblyVersion` in `AnyFSE.Version.props` set to `0.0.0`. To release, update `RELEASE.md`, commit the changes,
and push a version tag such as `v0.90.27`. Before compiling the components and installer, CI sets `AssemblyVersion` in each
build checkout to `0.90.27`. The same version is passed to the scanning and publication jobs for filenames and release titles.

The `publish-release` job uses those notes as the GitHub Release description and attaches `AnyFSE.Installer.<version>.exe`
and `AnyFSE.<version>.pdb.zip`. The application ZIP is embedded in the installer and is not attached separately.
Existing releases are not overwritten. Publication runs only for pushed
version tags after VirusTotal scanning succeeds; ordinary branch pushes do not publish. Releases are marked as pre-releases
and do not replace the latest stable release. The signed installer is scanned and published; a signing failure stops publication.

Release descriptions start with two left-aligned badges on one line: a versioned installer download badge and a green
`VirusTotal | Passed` badge linking to the installer's SHA-256 report. After a blank line, `📦 Download:` provides a direct
link to the installer. The download badge shows the versioned EXE's download count. The release notes follow without an extra heading.

Set the Actions secret `VIRUSTOTAL_API_KEY` before enabling publication. The scan waits up to 20 minutes for a completed
analysis and rejects malicious or suspicious detections, empty engine results, API failures, and timeouts. Its JSON result is
saved as the `virustotal-result` artifact. Publication verifies that the installer SHA-256 matches that result. `Passed` describes
the completed analysis at publication time; follow the report link to see any later changes.

The final cleanup removes temporary Actions artifacts even when the build, scan, or publication fails. Download published
installers and symbols from the pre-release's Assets section; cleanup does not delete release attachments or workflow logs.

### Configure private certificate signing

Signing uses `scripts/Sign-Files.ps1` and Windows SDK SignTool. Both binaries and the installer are signed using SHA-256,
with an RFC 3161 timestamp from `http://timestamp.digicert.com`. The certificate is restored into a temporary PFX file outside
artifact directories and deleted in `finally`, including when signing fails. The certificate is not imported into a persistent
Windows certificate store. The password is passed to SignTool within the signing step and is never written to workflow files.

You need a PFX/PKCS#12 file containing your code-signing certificate and its private key. A `.cer` file alone cannot sign.
If the certificate is in Windows, open `certmgr.msc`, locate it under Personal -> Certificates, choose All Tasks -> Export,
select **Yes, export the private key**, choose PFX, and protect it with a strong password. If the private key cannot be exported,
this PFX-based workflow cannot use that certificate.

To copy the PFX as Base64, run locally with your actual path:

```powershell
[Convert]::ToBase64String([IO.File]::ReadAllBytes('C:\Private\AnyFSE-signing.pfx')) | Set-Clipboard
```

In the GitHub repository, open **Settings -> Secrets and variables -> Actions**. Add:

| Kind | Name | Value |
| --- | --- | --- |
| Secret | `SIGNING_PFX_BASE64` | The Base64 contents of your PFX, copied by the command above |
| Secret | `SIGNING_PFX_PASSWORD` | The password used to export the PFX |
| Secret | `VIRUSTOTAL_API_KEY` | VirusTotal API v3 key for the mandatory installer scan |

Create secrets with **New repository secret**.
Do not commit the PFX, its Base64 contents, or its password. PFX and P12 files are ignored by Git. Base64 is an encoding,
not encryption. Keep the PFX backup outside the repository. Old `SIGNPATH_*` secrets and variables are no longer used and can
be removed from GitHub settings.

After configuring the secrets, push a new version tag. The pipeline signs all five binaries before
embedding them in the installer, signs the outer installer, scans it with VirusTotal, and publishes the pre-release.
A failed signing command stops publication. Local installer build tasks use the certificate store instead of PFX secrets.

A self-signed or privately issued certificate does not automatically become trusted on other users' Windows installations;
those machines need to trust its issuing certificate. The workflow does not install your certificate on users' computers.
There is no APPX/MSIX archive to build or sign. The manifest Publisher defines the application identity independently of
Authenticode signing; do not change that identity when switching the signing certificate.

## Application identity

`AppxManifest.xml` is a static manifest copied directly into the installer payload together with `CustomCapability.SCCD` and `Assets`. It declares a package with `EntryPoint=Windows.FullTrustApplication` and `AllowExternalContent=true`; registration sets `ExternalLocationUri` to the installation directory. `AppListEntry=default` keeps AnyFSE visible in Start, as with the previous signed identity package. Start visibility is separate from external-location registration; do not set `AppListEntry=none` to suppress a duplicate uninstall entry, because it also removes the Start entry. The installer keeps its normal uninstall entry. No separate registration project or signed APPX/MSIX archive is used. Its registration version is fixed at `1.0.0.0`, independently of the binary version; `ForceUpdateFromAnyVersion` is enabled when registering updated files.

Keep `Identity Name`, `Identity Publisher`, and `Application Id` stable for upgrades. If the identity changes, update `PackageFamilyName`, `AppUserModelId`, and `PackageAtomName` in `src\App\Constants.hpp`. A changed identity also changes the per-user package data directory.

The executable does not embed a fixed `msix` identity: the same binary is used by the base package and per-user HomeApp packages with different names. Package activation selects the identity; direct EXE launches do not automatically acquire it.

For a fork, update `AssemblyCompany` and `AssemblyCopyright` in `AnyFSE.Version.props`. Update the manifest display strings separately. Also review release URLs and updater settings.

After registration, inspect the actual identity with:

```powershell
Get-AppxPackage -Name 'ArtemShpynov.AnyFSE' |
    Select-Object Name, Publisher, PackageFamilyName, PackageFullName, InstallLocation, IsDevelopmentMode
```

## Build the installer

Run `Build AnyFSE.Installer` from `.vscode/tasks.json` for the Release offline installer, or `Build AnyFSE.Installer Debug` for Debug.
Project references build the unsigned runtime binaries and uninstaller before creating the payload. CI uses the same Release
task after downloading the components and symbols from earlier jobs. It sets `BuildProjectReferences=false` for the installer
step to package those outputs without recompiling them. There is no separate installer build task for CI.

Expected outputs under `build\Release`:

- `AnyFSE.<version>.zip`
- `AnyFSE.<version>.pdb.zip`
- `AnyFSE.Installer.<version>.exe`

`AssemblyVersion` in `AnyFSE.Version.props` defaults to `0.0.0` for local builds. CI replaces it with the version from the tag
before building. This determines binary and installer versions and output filenames. Windows numeric file and product versions
use a fixed trailing zero (for example, `0.90.27.0`); displayed versions use `0.90.27`.

Release installers are named `AnyFSE.Installer.<version>.exe`, including the installer with an embedded payload. Debug keeps
`AnyFSE.Installer.exe` for the existing debugger launch configuration. The updater selects the installer whose filename matches
the release tag's version, stripping its leading `v` (for example, `v0.90.26` selects `AnyFSE.Installer.0.90.26.exe`).

## Installer payload and registration

`CreateInstallerArchives` recreates `build\<Configuration>\staging` and archives only that directory. After a successful Build, `CleanInstallerStaging` removes it. A failed build leaves it available for inspection.

The payload contains the five explicitly listed runtime binaries, `AppxManifest.xml`, `AppxManifest.template`, `CustomCapability.SCCD`, assets, localizations, and `resources.pri`. MakePri generates the resource index from the staging directory so Windows can select icon sizes, scale and unplated variants, and theme variants for JumpList icons. No APPX/MSIX archive or package certificate is created. Required missing inputs stop the build; stale output files are not used to discover payload contents.

Launcher HomeApp registration reads the UTF-8 `AppxManifest.template` beside the running executable and substitutes `%PACKAGE_NAME%` and `%LAUNCHER_NAME%` without parsing XML. Replacement values are XML-escaped. The package root is `%LOCALAPPDATA%\Packages\ArtemShpynov.AnyFSE_by4wjhxmygwn4\LocalState\HomeApp`. Registration writes the manifest and the `AnyFSE.exe` symbolic link to the package root and generates PNG logos in its `Assets` subdirectory. The link points to the shared executable in Program Files. `ExternalLocationUri` points to the package root, and the HomeApp template declares `AllowExternalContent=true`. Packages::InstallPackage temporarily enables Developer Mode when necessary for registration and restores its previous value on exit. Selecting Native or None removes this user's HomeApp registration and leaves the generated files in the base package's `LocalState`. Keep the template's Identity Publisher consistent with `AppxManifest.xml` and Application Id with `PackageApplicationId` in `src/App/Constants.hpp`.

The installer copies these files into `%PROGRAMFILES%\AnyFSE` and registers `AppxManifest.xml` directly through the Windows Runtime API `PackageManager.RegisterPackageByUriAsync`, with `RegisterPackageOptions.DeveloperMode` and `ForceUpdateFromAnyVersion` enabled. `ExternalLocationUri` points to the installation directory containing `AnyFSE.exe`. Registration does not launch PowerShell or any other child process and does not require a package certificate.

HomeApp uses the statically included `src/Tools/PriIndexer.cpp` to write `resources.pri` in the package root before registration. Default, unplated and lightunplated candidates all reference `Assets\Square44x44Logo.png`; no image copies are needed. The primary map matches `ArtemShpynov.AnyFSE.<sid-hash>-<rid-base32>`. This runtime generation requires neither MakePri nor MrmSupport.dll; the base installer's existing MakePri step is unchanged. The user suffix is the 64-bit FNV-1a hash of the complete binary token-user SID, encoded as 13 lowercase Crockford Base32 characters, followed by a dash and the final SID subauthority (RID) in the same Base32 alphabet without leading zeros. The complete package name is at most 41 characters. Registration removes this user's package matching the current HomeApp PackageFamilyName before replacing files; Native/None removes that same package.

Developer Mode is enabled for registration if needed and restored to its previous state afterwards, including on failure. This permits the development SCCD used for `gamingHome`. Registration checks the deployment result and reports Windows deployment errors to the installer.

Full uninstall and downgrade (`/u` without `/v1`) remove HomeApp registrations across all users using `RemovalOptions::RemoveForAllUsers`. A package matches when its Identity Name starts with `ArtemShpynov.AnyFSE.` and its publisher ID matches the base AnyFSE publisher. Full uninstall also removes the current user's base AnyFSE package, and Windows clears that user's `LocalState`, including `HomeApp`. Downgrade switches the current user's HomeApp selection to the base AnyFSE identity and keeps the generated files in `LocalState`. Update (`/u /v1`) preserves the registrations and the generated files. Both installer-driven modes skip delayed self-deletion so the installer can reuse the installation path. `/u` is honored with or without `/s`.

The installer reads the installed package version through `Packages::GetPackageVersion` and compares it with `0.90.26` using the updater functions `ParseSemVer` and `SemVerGreater`, shared in `src\Updater\Version.hpp`. An absent package returns an empty version and skips migration.

The installer calls `Config::Load()` before removing the old version. For migration, it removes the old package, copies the application files, and registers the new manifest through Windows Runtime. After successful registration it calls `Config::Save()` to restore the loaded settings in `LocalState`. The installer and uninstaller do not access certificate stores.

When adding or renaming a runtime binary, update `ApplicationFiles` in `AnyFSE.Installer.vcxproj`. ZIP archives are created by MSBuild's `ZipDirectory`; the installer extracts them with vendored miniz 3.1.2. Offline installation reads the embedded RCDATA directly from memory.

## Microsoft Store listing

`XPFM6KZ5SD704G` is the product ID of the EXE installer listing, separate from the application identity. Rebuilding locally does not update the Store listing; publish a submission in Partner Center to update its installer URL.

## Scan the offline installer with VirusTotal

Set your VirusTotal API v3 key in the environment before starting VS Code, so the integrated terminal and tasks inherit it:

```powershell
$env:VIRUSTOTAL_API_KEY = '<your API key>'
code .
```

Run the `Build AnyFSE.Installer and check with VirusTotal` task. It builds the offline installer, uploads the newest matching file from
`build\Release`, waits for the analysis, and fails if any engine reports it as `malicious` or `suspicious`.

The task uses the public VirusTotal file-upload API. Uploaded files may be shared with VirusTotal partners; do not use it for confidential builds.
The free public API is rate-limited, so the scan can take several minutes. The script also accepts an explicit file when run manually:

```powershell
.\scripts\Check-VirusTotal.ps1 -FilePath .\build\Release\AnyFSE.Installer.0.90.26.exe
```

## Disable update checks

For a private/offline build, disable update checks in code instead of relying only on user settings.

1. In `src\Configuration\Config.cpp`, make the default settings manual and silent:

```cpp
int  Config::UpdateCheckInterval = -2;     // Manual
bool Config::UpdateNotifications = false;  // No update notifications
```

In the same file, also keep the `/Update/CheckInterval` load fallback as `-2` and change the `/Update/Notifications` fallback to `false`.

2. In `src\AppSettings\SettingsDialog.Update.cpp`, comment out the manual button network trigger:

```cpp
void SettingsDialog::OnCheckUpdate()
{
    // Update checks are disabled for offline/private builds.
    // Updater::CheckUpdateAsync(Config::UpdatePreRelease, m_hDialog, WM_UPDATE_NOTIFICATION);
    // UpdateVersionStatusDelay(10);
}
```

3. In `src\AppSettings\SettingsPages\UpdatePage.cpp`, comment out the "On settings open" trigger:

```cpp
void UpdatePage::UpdateSettingsChangedCheck()
{
    UpdateSettingsChanged();

    // Update checks are disabled for offline/private builds.
    // if (Config::UpdateCheckInterval == -1)
    // {
    //     Updater::CheckUpdateAsync(Config::UpdatePreRelease, m_dialog.GetHwnd(), SettingsDialog::WM_UPDATE_NOTIFICATION);
    // }
}
```

4. In `src\Updater\Updater.cpp`, guard the scheduled/timed trigger as a no-op:

```cpp
int ScheduledCheckAsync(const std::wstring& lastCheck, int checkInterval, bool includePreRelease, HWND hWnd, UINT uMsg)
{
    // Update checks are disabled for offline/private builds.
    return checkInterval;

    /*
    if (checkInterval <= 0)
    {
        return checkInterval;
    }

    int since = GetSince(lastCheck);

    log.Debug("Check schedule interval: lastChecked=%s (%ds/%.2fh ago)", Unicode::to_string(lastCheck).c_str(), since, (float)since / 3600);

    if (since < checkInterval * 3600)
    {
        return checkInterval * 3600 - since;
    }

    log.Debug("Run check");

    CheckUpdateAsync(includePreRelease, hWnd, uMsg);
    return checkInterval * 3600;
    */
}
```

5. Optional cleanup: update or clear the release URLs in `src\App\Constants.hpp` and `src\Updater\Updater.cpp` so accidental future calls do not contact the upstream project.

Runtime/user setting for existing installs:

- Open Settings -> Update settings.
- Set Check period to Manual.
- Disable update notifications.
