# Подключение SignPath к сборке AnyFSE

Описание подготовлено 17 декабря 2026 года по текущей ветке `multi-users-v2`.
Workflow, проверка результата и два XML реализованы в репозитории.
Настройки аккаунта SignPath и реальный запрос подписи ещё не проверены.
Актуальные инструкции по включению находятся в разделе SignPath в `build.md`.
Ниже сохранён исторический проект решений и проверок для внедрения. Вариант выбора провайдера и PFX отменён: GitHub Actions всегда использует SignPath, локальный скрипт требует `-Subject`.

## Предлагаемая схема

Сохранить существующий порядок сборки и добавить выбор поставщика подписи
`pfx` или `signpath`. По умолчанию оставить `pfx`, чтобы существующие
запуски продолжали использовать текущий способ.

```text
build-binaries
    ↓
sign-binaries        PFX или SignPath
    ↓
build-installer      упаковка уже подписанных EXE/DLL
    ↓
sign-installer       тот же поставщик подписи
    ↓
scan-installer       проверка итогового файла в VirusTotal
    ↓
publish-release
```

Для SignPath нужны два последовательных запроса на подпись за один релиз.
Первый подписывает пять компонентов, второй подписывает установщик.

В `AnyFSE.Installer.vcxproj` target `CreateInstallerArchives` берёт готовые
компоненты из `build/Release`, создаёт payload ZIP и включает его в EXE через
`RCDATA` в `src/Installer/Installer.rc`.
SignPath описывает `pe-file` как несоставной формат. Поэтому рассчитывать
на автоматическую перепаковку произвольного ZIP в ресурсах нашего EXE нельзя.
Двухэтапная схема обеспечивает подпись и внутренних файлов, и внешнего
установщика. [Справочник форматов SignPath](https://docs.signpath.io/artifact-configuration/reference).

## Что настроить в существующем аккаунте

В проекте SignPath указать репозиторий `https://github.com/ashpynov/AnyFSE`.
Добавить GitHub.com в Trusted Build Systems организации и связать его с
проектом. Для Open Source Code Signing проверка доверенной сборки и
происхождения обязательна. Все предшествующие подписи задания должны
выполняться на GitHub-hosted runners. Текущий `windows-2022` подходит.
[Интеграция с GitHub](https://docs.signpath.io/trusted-build-systems/github).

Создать две artifact configurations, например `anyfse-binaries-zip` и
`anyfse-installer`. Создать или выбрать signing policy с нужным сертификатом
и выдать CI-пользователю право Submitter. Возможные названия политик
`test-signing` и `release-signing` приведены как примеры, фактические
slug нужно взять из аккаунта.

В release policy настроить допустимые ветки согласно реальному процессу
релизов. Workflow запускается по тегу, поэтому перед включением production
подписи проверить, что SignPath принимает происхождение выбранного тега
и его коммита. Условие `on.push.tags` в YAML само по себе не заменяет
настройку Verify origin в SignPath.
[Настройка проектов и политик](https://docs.signpath.io/projects),
[проверка происхождения](https://docs.signpath.io/origin-verification/).

Ручное подтверждение каждого запроса можно включить в signing policy.
Это выбор процесса релизов. При его включении надо учитывать два запроса
и увеличить таймауты jobs и ожидания action.

SignPath GitHub App необходим для анализа audit log. Документация не
требует его безусловной установки для каждого публичного репозитория.
Доступ приложения к AnyFSE следует настроить, если выбранные политики
используют этот механизм.
[Требования GitHub connector](https://docs.signpath.io/trusted-build-systems/github).

## Конфигурации артефактов

В репозитории предлагается хранить XML в `signing/signpath/`, а их копии
зарегистрировать в проекте SignPath. Файлы в Git служат версионируемым
описанием, action выбирает серверную конфигурацию по slug и автоматически
XML из репозитория не загружает.

Для первого запроса использовать ZIP, который уже создаёт
`actions/upload-artifact@v7` из пяти отдельных файлов. Дополнительный ZIP
создавать не требуется. Иначе получится лишний уровень вложенности.
Документация рекомендует загрузить образец артефакта для проверки структуры.
[Artifact Configuration](https://docs.signpath.io/artifact-configuration/).

Предлагаемое содержимое `signing/signpath/runtime-binaries.xml` соответствует
корню текущего артефакта `unsigned-binaries`.

```xml
<artifact-configuration xmlns="http://signpath.io/artifact-configuration/v1">
  <zip-file>
    <pe-file path="AnyFSE.exe">
      <authenticode-sign />
    </pe-file>
    <pe-file path="AnyFSE.UI.dll">
      <authenticode-sign />
    </pe-file>
    <pe-file path="AnyFSE.ACSEFilterHook.dll">
      <authenticode-sign />
    </pe-file>
    <pe-file path="AnyFSE.ACSEFilterInjector.exe">
      <authenticode-sign />
    </pe-file>
    <pe-file path="unins000.exe">
      <authenticode-sign />
    </pe-file>
  </zip-file>
</artifact-configuration>
```

Второй GitHub-артефакт тоже остаётся ZIP, хотя содержит только один EXE.
Предлагаемое содержимое `signing/signpath/installer.xml` следующее.

```xml
<artifact-configuration xmlns="http://signpath.io/artifact-configuration/v1">
  <zip-file>
    <pe-file path="AnyFSE.Installer.*.exe">
      <authenticode-sign />
    </pe-file>
  </zip-file>
</artifact-configuration>
```

Элементы без изменённых `min-matches` и `max-matches` требуют ровно одно
совпадение. Таким образом, каждый компонент обязателен, а installer pattern
должен находить один EXE. Названия файлов перечислены явно, чтобы случайно
не включить сторонние DLL в подпись.
[Синтаксис и количество совпадений](https://docs.signpath.io/artifact-configuration/syntax).

Перед использованием проверить оба XML по схеме из интерфейса SignPath
и на реальных образцах GitHub-артефактов. Позже можно добавить ограничения
`product-name`, `company-name` и версий по фактическим PE-ресурсам каждого
файла. Это дополнительное усиление конфигурации, не условие первого подключения.
[Примеры ограничений метаданных](https://docs.signpath.io/artifact-configuration/examples).

## Переключение между SignPath и текущей подписью

Предлагается добавить repository variable `SIGNING_PROVIDER` с двумя
допустимыми значениями.

| Значение | Действие |
| --- | --- |
| Пустое или `pfx` | Существующие jobs используют `scripts/Sign-Files.ps1` |
| `signpath` | Те же jobs вызывают SignPath action |
| Любое другое | Ошибка конфигурации до подписания |

В `build-binaries` один раз вычислить и проверить значение, затем передать
его через job outputs. `build-installer` передаёт этот же output дальше
в `sign-installer`. Это закрепляет один поставщик для всего релиза.

Условные steps внутри существующих `sign-binaries` и `sign-installer`
позволяют сохранить их имена и зависимости. Если создать два взаимоисключающих
набора jobs, придётся дополнительно обрабатывать skipped dependencies.
Для текущего workflow такая перестройка не нужна.

PFX-steps, их secrets и `scripts/Sign-Files.ps1` сохранить. Для SignPath
не выполнять PFX-steps. После сбоя выбранной подписи останавливать релиз.
Автоматический переход на другого поставщика не предусмотрен.

Локальная подпись из хранилища сертификатов через `-Subject` и MSBuild
`SELF_SIGN` также сохраняется. В текущем `.vscode/tasks.json` задача
`Build AnyFSE.Installer` задаёт `SELF_SIGN=false`, хотя `build.md`
описывает её как включающую локальную подпись. При документировании нового
варианта следует исправить это расхождение, сохранив текущее значение задачи.

## Изменения GitHub Actions

В `.github/workflows/build.yml` потребуется следующее.

1. Добавить проверку и output выбранного `signing-provider`.
2. У step загрузки `unsigned-binaries` добавить `id: upload-unsigned-binaries`.
   В outputs `build-binaries` передать
   `unsigned-artifact-id: ${{ steps.upload-unsigned-binaries.outputs.artifact-id }}`.
3. Аналогично добавить `id: upload-unsigned-installer` и output
   `unsigned-artifact-id` в `build-installer`.
4. В signing jobs добавить `permissions: { contents: read, actions: read }`.
5. Сохранить условный PFX-путь и добавить условный SignPath-путь.
6. После обоих путей проверять полученные подписи и загружать результат под
   прежними именами `signed-binaries` и `signed-installer`.
7. Продолжить сборку через `scripts/Invoke-BuildTask.ps1` и существующие
   задачи VS Code.

GitHub connector получает уже загруженный Actions artifact по ID.
Загрузка локального файла напрямую через общий API вместо GitHub action
не обеспечивает ту же схему проверки происхождения.
[GitHub Trusted Build System](https://docs.signpath.io/trusted-build-systems/github).

Ниже приведён фрагмент нового step в `sign-binaries`. Это пример для
будущего изменения workflow, а не уже установленная конфигурация.

```yaml
- name: Sign binaries with SignPath
  if: needs.build-binaries.outputs.signing-provider == 'signpath'
  id: signpath
  uses: signpath/github-action-submit-signing-request@v3
  with:
    api-token: ${{ secrets.SIGNPATH_API_TOKEN }}
    organization-id: ${{ vars.SIGNPATH_ORGANIZATION_ID }}
    project-slug: ${{ vars.SIGNPATH_PROJECT_SLUG }}
    signing-policy-slug: ${{ vars.SIGNPATH_SIGNING_POLICY_SLUG }}
    artifact-configuration-slug: anyfse-binaries-zip
    github-artifact-id: ${{ needs.build-binaries.outputs.unsigned-artifact-id }}
    wait-for-completion: true
    output-artifact-directory: signed-binaries
```

В `sign-installer` источник ID заменяется на
`needs.build-installer.outputs.unsigned-artifact-id`, конфигурация на
`anyfse-installer`, выходной каталог на `signed-installer`.
Каталоги перед SignPath-step должны быть пустыми, без копий неподписанного
входа. Это позволит проверке результата обнаружить отсутствующие файлы.

Версия `v3` соответствует текущему примеру документации. При внедрении
можно закрепить проверенный commit SHA action для воспроизводимости.
Параметр `connector-url` лучше оставить по умолчанию, чтобы использовать
значение из выбранной версии action.

Для ZIP оставить стандартное извлечение результата. Не включать
`archive: false` у upload-artifact и `skip-decompress: true` у SignPath action
в приведённой схеме.
Action предоставляет ID и URL запроса, которые полезно записывать в
`GITHUB_STEP_SUMMARY`. Параметры ожидания доступны отдельно от
`timeout-minutes` самого job.
[Определение action v3](https://raw.githubusercontent.com/SignPath/github-action-submit-signing-request/v3/action.yml).

## Секреты и переменные

| Тип | Имя | Назначение |
| --- | --- | --- |
| Variable | `SIGNING_PROVIDER` | `pfx` или `signpath`, по умолчанию `pfx` |
| Secret | `SIGNPATH_API_TOKEN` | Токен CI-пользователя с правом Submitter |
| Variable | `SIGNPATH_ORGANIZATION_ID` | ID существующей организации |
| Variable | `SIGNPATH_PROJECT_SLUG` | Slug проекта AnyFSE в аккаунте |
| Variable | `SIGNPATH_SIGNING_POLICY_SLUG` | Slug выбранной signing policy |
| Secret | `SIGNING_PFX_BASE64` | Существующий сертификат для PFX-варианта |
| Secret | `SIGNING_PFX_PASSWORD` | Существующий пароль для PFX-варианта |

Названия двух artifact configurations фиксируются в workflow. Если в
аккаунте будут выбраны другие slug, их нужно согласованно поменять.
Содержимое токенов, сертификатов и реальные настройки аккаунта здесь
не исследовались.

## Сборка установщика и публикация

`build-installer` должен получать только результат успешной подписи пяти
компонентов. Сохранить `BuildProjectReferences=false`, иначе MSBuild может
пересобрать компоненты и заменить уже подписанные файлы.

После SignPath не изменять PE-ресурсы и не перепаковывать установщик.
Подготовка версии через `Set-ReleaseVersion.ps1` остаётся до сборки.
Payload ZIP создаётся после подписи компонентов и до подписи установщика.
PDB передаются отдельно и в запрос подписи не включаются.

Для текущей регистрации через `AppxManifest.xml` не требуется менять
`Publisher`, пакетную идентичность или SCCD ради смены Authenticode
сертификата EXE/DLL. Сейчас проект не создаёт подписываемый APPX/MSIX.
Правило совпадения Publisher и сертификата для подписанного MSIX относится
к другому формату поставки. Менять регистрацию приложения в этой задаче
не предлагается.

VirusTotal и проверку SHA-256 перед публикацией сохранить. Они уже
работают с `signed-installer`, поэтому переключение поставщика не требует
изменения этого интерфейса.

Отдельно предлагается изменить cleanup. Сейчас `cleanup-artifacts`
удаляет все Actions artifacts даже при ошибке сборки. Для SignPath
целесообразно сохранить их на период диагностики, не более 1 дня через
`retention-days`, и пропускать немедленное удаление для этого режима.
Это выбранная рекомендация для диагностики и аудита, не заявленное
требование SignPath. Для PFX сохранить прежнее поведение.

## Проверки при внедрении

1. Выполнить пробный запуск с тестовой signing policy без публикации релиза.
   На этом этапе временно исключить `publish-release` в тестовом workflow
   или добавить явный параметр публикации.
2. Проверить, что получены ровно пять ожидаемых файлов, затем ровно один
   установщик, и проверить Authenticode каждого результата.
3. Для release-сертификата проверить доверенную цепочку Windows, ожидаемого
   подписанта и timestamp. При тестовом сертификате учитывать его доверие
   на тестовой машине. Настройку timestamp проверить в SignPath и фактической
   подписи, существующий `TimestampUrl` PFX-скрипта туда не передаётся.
4. Извлечь payload из собранного установщика и сравнить хеши компонентов с
   результатом `sign-binaries`. Это проверит отсутствие пересборки между этапами.
5. Удалить один обязательный компонент в тестовом входе и убедиться, что
   artifact configuration отклоняет запрос. Проверить отказ подписи и
   отсутствие дальнейшей публикации.
6. Проверить происхождение release-тега и ограничения signing policy в
   SignPath, а также оба запроса и ссылку на GitHub run.
7. Выполнить проверку с `SIGNING_PROVIDER=pfx`, чтобы подтвердить сохранение
   текущего пути и идентичный состав выходных артефактов.

## Объём реализации

| Файл или настройка | Предлагаемое изменение |
| --- | --- |
| `.github/workflows/build.yml` | Выбор поставщика, artifact IDs, SignPath-steps, проверка результата, retention |
| `signing/signpath/runtime-binaries.xml` | Конфигурация подписи пяти компонентов |
| `signing/signpath/installer.xml` | Конфигурация подписи установщика |
| `build.md` | Инструкция по обоим путям и исправление описания `SELF_SIGN` |
| GitHub repository settings | Новый secret и variables |
| SignPath project | Две artifact configurations, сертификат, policy, CI-доступ и Trusted Build System |

Вносить изменения в C++ для такого подключения не требуется.
Существующие `scripts/Sign-Files.ps1`, MSBuild hooks локальной подписи и
задачи сборки можно сохранить.
