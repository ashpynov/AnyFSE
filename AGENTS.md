# Instructions for Agents

## Build

- Treat `.vscode/tasks.json` as the source of truth for all build commands and Visual Studio environment setup.
- Before building, read the current `.vscode/tasks.json`; do not guess or hardcode the Visual Studio installation path, MSBuild command,
  configuration, platform, or targets.
- On Windows, run build tasks through the shell defined by `windows.options.shell.executable`. Prepend the values from
  `windows.options.shell.args` to the selected task command so that the Visual Studio developer environment is activated first.
- Choose the task whose `label` matches the required artifact and configuration. Use its `command` and `args` without changing their meaning.
- Run every task listed in `dependsOn` before the selected task, preserving the dependency order and using each referenced task's own `command` and `args`.
- Run build commands from the repository root unless the selected task explicitly specifies another working directory.
- If the required task or environment setup is missing or cannot be executed, report the exact task label and failure instead of silently
  substituting another build command.

## C++ Style

- Prefer explicit types over `auto`. Use `auto` only when spelling out the type would materially reduce readability, such as complex iterator or template types.
- Use C-style casts `(Type)value` instead of `static_cast<Type>(value)` in project code.
- Source lines up to 160 characters are acceptable. Do not wrap readable code to satisfy a narrower limit; split lines that exceed 160 characters.
- Move string literals that represent paths, registry keys or values, protocol names, executable names, service names, and similar identifiers
  into the appropriate `Constants` module instead of embedding them at call sites. Keep implementation-only constants in their `.cpp` file; do not promote them to shared constants.
- Outside the registry module itself, perform registry access through `Tools::Registry`; do not call the Windows registry APIs directly.
- Respect the short namespace aliases exposed by project modules. For example, use `Registry::` for `Tools::Registry` when the alias from
  `Tools/Registry.hpp` is available.
- Avoid introduce `using namespace` or individual `using` declarations except local single place case. Prefer a short namespace alias such as
  `namespace c = AnyFSE::App::Constants;` and access constants as `c::Name`.
- Do not specify *W versions of API.
- Prefer anonymous namespaces for private helpers and state instead of `static` linkage.
- Place anonymous namespaces at the top of the file, inside the enclosing named namespace immediately after any static variables.
- Reuse shared helpers instead of duplicating implementations such as HRESULT checks and COM initialization scopes.

## COM Code

- Include `Tools/Com.hpp` and use `Com::Ptr<T>` instead of `Microsoft::WRL::ComPtr<T>` in new or modified COM methods.
- Keep `Com::Ptr<T>` minimal: use `Get()`, `operator->`, `operator&`, boolean checks and `As()` as needed. It owns an interface reference,
  releases it automatically and supports moves, not copies. `&ptr` releases its previous interface before receiving a COM output parameter.
- Use `Com::Scope` for COM initialization instead of defining another scope class or manually pairing initialization and cleanup.
  Declare it before the COM pointers so that the interfaces are released before COM is uninitialized.
- Check HRESULT results with the shared `TRY(expression)` macro. Do not introduce local `Check` helpers or duplicate `TRY` definitions.
  Preserve single evaluation of the expression and include the HRESULT, source file and call-site line number in exceptions.
- Use `TRY_IGNORE(command, error)` to ignore one expected Win32 error code (for example, `ERROR_FILE_NOT_FOUND`). The macro converts
  that code with `HRESULT_FROM_WIN32`; the command is evaluated once and other failing HRESULTs still throw.
- In COM code sections, group variable declarations at the beginning of the relevant logical scope, especially all `Com::Ptr<T>` declarations.
  Do not interleave declarations with blocks of `TRY(...)` calls. This grouping rule applies to COM code, not to C++ code in general.
- Keep the operations below the declaration block, grouped into readable sequences of `TRY(...)` calls. For values obtained from earlier
  operations, declare the output variables in the declaration block and assign or populate them in the operation block.

## Tests

- Use doctest from `tests/doctest.h` (upstream v2.5.3) and the shared `tests/TestMain.cpp` entry point.
- Add `TEST_CASE` checks to an existing suite when appropriate. Do not introduce a separate `main`, assertion helper or PowerShell runner for each change.
- Build with the `Build tests` task; run all suites with `Run tests`. TestMate C++ uses the same build task and `build/tests/*.tests.exe` executables.
- Keep Win32 mocks isolated from other suites. User-path scenarios have separate executables because the production code caches the user token and SID.
- Keep tests focused on meaningful behavior. Mechanical edits and simple reversible changes do not each need new tests.
