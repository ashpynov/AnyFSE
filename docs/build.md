# Build and release

AnyFSE uses Visual Studio C++ projects for the runtime, UI, ASUS integration, installer and uninstaller.
See [architecture](architecture.md) for component boundaries and [installation and user data](structure.md) for deployment.

## Toolchain and task model

The current projects use C++17, Visual Studio 2022 with the Desktop development with C++ workload, MSVC v143 and
Windows SDK 10.0.26100.0. Configured build tasks target x64.

[`.vscode/tasks.json`](../.vscode/tasks.json) is the source of truth for task commands, configurations, dependencies and
Windows shell setup. Read it before building. Run the selected task from the repository root through its configured shell,
activating the Visual Studio environment first and executing dependencies in order. Report missing tasks or environment
failures rather than substituting another build invocation.

The environment wrapper discovers a suitable Visual Studio installation, supporting different installed editions.
[`scripts/Invoke-BuildTask.ps1`](../scripts/Invoke-BuildTask.ps1) provides a PowerShell 7 entry point for the same task model;
it reads the task file instead of maintaining separate build commands.

| Task family | Purpose and behavior |
| --- | --- |
| Application Debug / Release | Builds the EXE, UI and ASUS components. The Release task also builds the uninstaller for packaging. |
| Installer Debug / Release | Builds dependencies and assembles an offline installer with an embedded payload. Release output is versioned; Debug keeps a stable filename for debugging. |
| Uninstaller Debug / Release | Builds the removal executable independently. |
| Build tests / Run tests | Builds doctest suites and runs them. Run tests depends on Build tests. |
| Installer with VirusTotal scan | Builds the Release installer, uploads it and waits for analysis; requires a VirusTotal API key. |
| Clean Debug | Cleans Debug build outputs. |

## Artifacts and packaging

Outputs are placed under `build/<Configuration>`. The installer project explicitly lists runtime payload files and combines
them with manifests, assets, translations and resource indexes. Update that list when adding or renaming a runtime binary.
Required missing inputs fail the build instead of being replaced by files discovered in the output directory.

The build prepares a staging directory, creates the application ZIP and symbol archive, then embeds the payload in the
offline installer. Successful builds remove staging; failed builds leave it available for inspection. Package registration
happens at installation/runtime using generated per-user manifests and resource indexes.

[`AnyFSE.Version.props`](../AnyFSE.Version.props) supplies shared version and product metadata. Local builds use its checked-in
version; release CI derives the version from the pushed tag in each build checkout. Binary/installer versions and output
filenames follow that release version, while package registration versions are maintained separately in the manifests.

## Signing and release pipeline

Local tasks produce unsigned binaries by default. Optional local Release installer signing uses an existing valid
code-signing certificate with a private key, selected by the configured company subject. Payload binaries are signed
before packaging, then the installer is signed. The signing script does not create, import or delete certificates.

[The GitHub Actions workflow](../.github/workflows/build.yml) starts on version tags. It has separate stages to build runtime
binaries, sign them with SignPath, assemble the installer, sign the installer and scan the final result with VirusTotal.
Installer assembly reuses the signed binaries without rebuilding project references. Signing or scanning failures stop
later stages; unsigned files are not a fallback. Workflow artifacts currently have one-day retention.

SignPath requires an API-token secret, organization/project/policy variables and the two server-side artifact configurations
corresponding to [`signing/signpath`](../signing/signpath). VirusTotal requires an API-key secret. The scan rejects malicious
or suspicious detections and incomplete or failed analysis. The local scan task also uploads to the public VirusTotal API,
so submitted binaries may be shared with its partners.

The publication stage creates a GitHub pre-release from the signed, scanned
installer and symbol archive, checks that the published installer matches the scanned file and uses the root
[`RELEASE.md`](../RELEASE.md) as release notes. The application ZIP remains embedded in the installer.

## Verification and development

Tests use doctest and a shared test entry point, with executables under `build/tests`. Suites cover configuration,
command dispatch, registration/installation, helper operations, elevation approvals, resource indexing and ASUS input
filtering. Win32 mocks are isolated by suite; user-path scenarios use separate executables because identity is cached.
The resource-index checks also compare generated resource candidates with Windows SDK tooling.

The runtime depends on Windows gaming APIs and checks availability before entering FSE workflows. Use the repository's
VS Code debug configurations for the relevant execution mode. Direct EXE runs resolve the same user storage model,
so debugging configuration changes can affect the installed user's settings.

For a fork, review product metadata, package publisher/name prefixes, registration templates, signing configuration and
release/update locations together. The updater and online installer code contain release-source selection; changing the
repository alone does not redirect them. Manual update settings control scheduling, while a fully offline distribution
must also account for manual checks and other network entry points in the UI and updater.
