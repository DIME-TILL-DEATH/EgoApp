# Ручная нотариализация EgoGIG для macOS

Эта инструкция предназначена для **Standalone-пакета**, который распространяется вне Mac App Store. Нотариализация выполняется вручную после Release-сборки: CMake собирает приложение, подписывает его и установочный пакет, а затем копирует подписанный пакет сюда, рядом с этой инструкцией:

`deploy_mac/Standalone/EgoGig.pkg`

После нотариализации готовый пакет будет называться `EgoGig-notarized.pkg`. Исходный подписанный `EgoGig.pkg` сохраняется без изменений.

> App Store-сборка не проходит эту процедуру. Она подписывается сертификатом Apple Distribution и отправляется через App Store Connect.

## 1. Постоянные сведения проекта

Эти значения уже известны и не требуют повторного поиска:

| Назначение | Значение |
|---|---|
| Developer name | `AMT corporation S.R.L.` |
| Team ID | `4PGXCAZDT5` |
| Application Bundle ID | `com.amtelectronics.EgoGIG` |
| Helper signing identifier | `com.amtelectronics.EgoGIG.wavconverter` |
| Сертификат подписи приложения | `Developer ID Application: AMT corporation S.R.L. (4PGXCAZDT5)` |
| Сертификат подписи установщика | `Developer ID Installer: AMT corporation S.R.L. (4PGXCAZDT5)` |
| Исходный подписанный пакет | `deploy_mac/Standalone/EgoGig.pkg` |
| Итоговый пакет | `deploy_mac/Standalone/EgoGig-notarized.pkg` |

Bundle ID чувствителен к регистру. Не переводить его в нижний регистр.

## 2. Что должно быть настроено на Mac

Нужны:

- macOS с Xcode Command Line Tools;
- действующее членство Apple Developer Program для команды с Team ID `4PGXCAZDT5`;
- установленный в Keychain сертификат `Developer ID Application`;
- установленный в Keychain сертификат `Developer ID Installer`;
- учётные данные для Apple notarization, сохранённые в Keychain через `notarytool`.

Проверить наличие инструментов:

```bash
xcrun --find notarytool
xcrun --find stapler
xcrun --find codesign
xcrun --find productbuild
```

Проверить сертификат приложения, используемый командой `codesign`:

```bash
security find-identity -v -p codesigning
```

В этом списке должен присутствовать:

- `Developer ID Application: AMT corporation S.R.L. (4PGXCAZDT5)`.

Сертификат установщика проверяется отдельно, без фильтра политики `codesigning`:

```bash
security find-identity -v
```

В полном списке действительных identities должен присутствовать:

- `Developer ID Installer: AMT corporation S.R.L. (4PGXCAZDT5)`.

Это разные назначения сертификатов. Отсутствие Developer ID Installer именно в выводе `security find-identity -v -p codesigning` само по себе не означает проблему: этот фильтр не следует использовать как проверку сертификата установщика. Сертификат Apple Distribution относится к App Store-подписи и не заменяет ни один из двух Developer ID сертификатов для Standalone.

Если нужная identity отсутствует в полном списке или не имеет соответствующего private key, восстанови сертификат и private key в Keychain. Окончательная проверка подписи установщика выполняется после сборки командой `pkgutil --check-signature EgoGig.pkg` (раздел 4).

## 3. Создание нового профиля учётных данных notarytool

Профиль Keychain — это локальная запись с учётными данными, которую `notarytool` использует для обращения к Apple. Его имя выбирается самостоятельно; оно не является Team ID, Bundle ID или идентификатором сертификата.

После обновления связки ключей старый профиль использовать не нужно. Создай новый, например:

```text
EgoGIG-Notarization
```

Есть два способа создать профиль. Достаточно выбрать один.

### Вариант A — Apple ID и app-specific password

1. Открой [Apple Account](https://account.apple.com/).
2. Перейди в **Sign-In and Security → App-Specific Passwords**.
3. Создай новый app-specific password. Название, например, `EgoGIG notarization`.
4. Скопируй пароль: Apple показывает его при создании.

Затем выполни в Terminal. Команда запросит пароль без отображения символов и не поместит сам пароль в историю команд shell:

```bash
read -s -p "App-specific password: " NOTARY_PASSWORD
echo
xcrun notarytool store-credentials "EgoGIG-Notarization" \
  --apple-id "APPLE_ID_EMAIL" \
  --team-id "4PGXCAZDT5" \
  --password "$NOTARY_PASSWORD"
unset NOTARY_PASSWORD
```

Замени `APPLE_ID_EMAIL` на Apple Account, который имеет доступ к команде Developer Team.

### Вариант B — App Store Connect API key

Этот вариант не требует app-specific password.

1. Открой [App Store Connect](https://appstoreconnect.apple.com/).
2. Перейди в **Users and Access → Integrations → App Store Connect API**.
3. Создай API key с ролью, имеющей необходимые права для notarization.
4. Сохрани файл `.p8` в надёжное место вне репозитория. Apple не позволяет повторно скачать закрытый ключ после закрытия окна создания.
5. Сохрани показанные Apple **Key ID** и **Issuer ID**.

Создай профиль:

```bash
xcrun notarytool store-credentials "EgoGIG-Notarization" \
  --key "/полный/путь/к/AuthKey_KEYID.p8" \
  --key-id "KEY_ID" \
  --issuer "ISSUER_ID"
```

Замени путь, `KEY_ID` и `ISSUER_ID` значениями из App Store Connect.

### Проверка профиля

После создания профиля проверь, что авторизация работает:

```bash
xcrun notarytool history --keychain-profile "EgoGIG-Notarization"
```

Команда должна успешно обратиться к сервису Apple и показать историю отправок (она может быть пустой). Если возникает ошибка авторизации, проверь Apple ID/API key, Team ID и доступность профиля в текущей связке ключей.

Профиль хранится в Keychain этого Mac. На другом Mac или после сброса Keychain его нужно создать заново. Не записывай пароль, содержимое `.p8` или секретные значения в репозиторий.

## 4. Сборка и проверка исходного пакета

Выполни обычную macOS Release-сборку с включённым Release packaging. После успешной сборки CMake скопирует подписанный пакет в `deploy_mac/Standalone/EgoGig.pkg`.

Из корня репозитория перейти в каталог:

```bash
cd deploy_mac/Standalone
```

Убедиться, что пакет существует:

```bash
test -f EgoGig.pkg && echo "Package found"
```

Проверить подпись установщика:

```bash
pkgutil --check-signature EgoGig.pkg
```

В выводе ожидается действительная подпись от:

`Developer ID Installer: AMT corporation S.R.L. (4PGXCAZDT5)`

Если проверка подписи не проходит, не отправляй пакет на notarization — сначала исправь сборку или сертификат.

При необходимости проверить подпись приложения внутри установленного пакета можно распаковать пакет во временный каталог:

```bash
mkdir -p /tmp/egogig-pkg-inspect
pkgutil --expand-full EgoGig.pkg /tmp/egogig-pkg-inspect
codesign --verify --deep --strict --verbose=2 \
  /tmp/egogig-pkg-inspect/Payload/EgoGIG.app
codesign -dv --verbose=4 \
  /tmp/egogig-pkg-inspect/Payload/EgoGIG.app
rm -rf /tmp/egogig-pkg-inspect
```

В деталях подписи приложения ожидается Developer ID Application от AMT corporation S.R.L. Проверка приложения является дополнительной диагностикой; обязательная проверка установочного пакета — `pkgutil --check-signature`.

## 5. Создание копии для нотариализации

Работай из `deploy_mac/Standalone`. Исходный пакет оставляем нетронутым:

```bash
cp -f EgoGig.pkg EgoGig-notarized.pkg
```

Именно `EgoGig-notarized.pkg` будет отправлен Apple и получит stapled ticket.

## 6. Отправка пакета Apple

```bash
xcrun notarytool submit EgoGig-notarized.pkg \
  --keychain-profile "EgoGIG-Notarization" \
  --wait
```

Команда ждёт окончания проверки. При успехе статус должен быть `Accepted`.

Сохрани **Submission ID** из вывода. Он понадобится, если Apple отклонит пакет или потребуется посмотреть подробный отчёт.

## 7. Если Apple отклонила пакет

Если статус не `Accepted` (например, `Invalid`), получи подробный отчёт, подставив Submission ID из предыдущего шага:

```bash
xcrun notarytool log "SUBMISSION_ID" \
  --keychain-profile "EgoGIG-Notarization" \
  developer_log.json
```

Открой `developer_log.json` и изучи сообщения об ошибках. Исправь причину в приложении/сборке, создай новый подписанный пакет и повтори процедуру. Не пытайся прикрепить ticket к пакету со статусом, отличным от `Accepted`.

Историю отправок можно посмотреть так:

```bash
xcrun notarytool history --keychain-profile "EgoGIG-Notarization"
```

## 8. Прикрепление ticket и финальные проверки

Выполнять только после статуса `Accepted`:

```bash
xcrun stapler staple EgoGig-notarized.pkg
```

Проверить ticket:

```bash
xcrun stapler validate EgoGig-notarized.pkg
```

Повторно проверить подпись установщика:

```bash
pkgutil --check-signature EgoGig-notarized.pkg
```

Дополнительная проверка Gatekeeper:

```bash
spctl --assess --type install --verbose=4 EgoGig-notarized.pkg
```

Для распространения использовать **только** `EgoGig-notarized.pkg`, если stapler validation и проверка подписи завершились успешно. `EgoGig.pkg` — исходный подписанный пакет до нотариализации; он остаётся для повторной процедуры и диагностики.

## 9. Краткая последовательность для последующих релизов

После того как профиль `EgoGIG-Notarization` создан и проверен, для каждого нового релиза достаточно:

```bash
cd deploy_mac/Standalone

pkgutil --check-signature EgoGig.pkg

cp -f EgoGig.pkg EgoGig-notarized.pkg

xcrun notarytool submit EgoGig-notarized.pkg \
  --keychain-profile "EgoGIG-Notarization" \
  --wait

# Продолжать только если Apple вернула Accepted:
xcrun stapler staple EgoGig-notarized.pkg
xcrun stapler validate EgoGig-notarized.pkg
pkgutil --check-signature EgoGig-notarized.pkg
spctl --assess --type install --verbose=4 EgoGig-notarized.pkg
```

Если отправка не завершилась со статусом `Accepted`, вместо stapling сначала получи отчёт командой из раздела 7.

## 10. Что нельзя помещать в репозиторий

Не добавлять в Git:

- app-specific password;
- пароль Apple Account;
- файл API key `.p8` и его содержимое;
- секретные значения или экспорт Keychain;
- локальные дампы учётных данных.

В репозитории хранятся только эта инструкция и постоянные несекретные сведения о продукте/команде. Сам профиль `EgoGIG-Notarization` хранится локально в Keychain.
