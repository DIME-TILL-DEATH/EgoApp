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

## 3. Проверка и создание профиля учётных данных notarytool

Профиль Keychain — локальная запись с учётными данными, которую `notarytool` использует для обращения к Apple. Его имя выбирается самостоятельно; оно не является Team ID, Bundle ID или идентификатором сертификата.

Для этого проекта используется имя профиля:

```text
AMT-Notarization
```

Сначала проверь, есть ли профиль на текущем Mac и работают ли сохранённые в нём учётные данные:

```bash
xcrun notarytool history --keychain-profile "AMT-Notarization"
```

Если команда успешно обращается к Apple и показывает историю отправок (она может быть пустой), профиль готов к использованию. Переходи к разделу 4. Создавать новый пароль приложения или профиль не нужно.

Если команда сообщает:

```text
Error: No Keychain password item found for profile: AMT-Notarization
```

значит, локальной записи с таким именем нет. Создай app-specific password и сохрани credentials в Keychain:

1. Открой [Apple Account](https://account.apple.com/).
2. Перейди в **Sign-In and Security → App-Specific Passwords**.
3. Создай новый пароль приложения, например с названием `AMT-Notarization`.
4. Сразу скопируй пароль и сохрани его в менеджере паролей: Apple показывает значение только один раз.
5. В Terminal выполни команды ниже. Укажи Apple Account, который входит в команду Developer Team с Team ID `4PGXCAZDT5`. Первая команда запросит пароль без отображения символов; сам пароль не попадёт в историю команд shell.

```bash
printf "App-specific password: "
read -s NOTARY_PASSWORD
printf "\n"
xcrun notarytool store-credentials "AMT-Notarization" \
  --apple-id "APPLE_ID_EMAIL" \
  --team-id "4PGXCAZDT5" \
  --password "$NOTARY_PASSWORD"
unset NOTARY_PASSWORD
```

Замени `APPLE_ID_EMAIL` на адрес своего Apple Account. Не вставляй пароль приложения непосредственно в команду и не сохраняй его в файлах репозитория.

После создания профиля повтори проверку:

```bash
xcrun notarytool history --keychain-profile "AMT-Notarization"
```

Если профиль найден, но Apple возвращает ошибку авторизации или недостаточных прав, проверь, что этот Apple Account добавлен в Developer Team и имеет разрешение на notarization. App-specific password не обходит права команды; при отсутствии разрешения его должен выдать администратор команды.

Профиль хранится в Keychain этого Mac. На другом Mac или после сброса Keychain его нужно создать заново. Не записывай пароль, секретные значения или экспорт Keychain в репозиторий.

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
  --keychain-profile "AMT-Notarization" \
  --wait
```

Команда ждёт окончания проверки. При успехе статус должен быть `Accepted`.

Сохрани **Submission ID** из вывода. Он понадобится, если Apple отклонит пакет или потребуется посмотреть подробный отчёт.

## 7. Если Apple отклонила пакет

Если статус не `Accepted` (например, `Invalid`), получи подробный отчёт, подставив Submission ID из предыдущего шага:

```bash
xcrun notarytool log "SUBMISSION_ID" \
  --keychain-profile "AMT-Notarization" \
  developer_log.json
```

Открой `developer_log.json` и изучи сообщения об ошибках. Исправь причину в приложении/сборке, создай новый подписанный пакет и повтори процедуру. Не пытайся прикрепить ticket к пакету со статусом, отличным от `Accepted`.

Историю отправок можно посмотреть так:

```bash
xcrun notarytool history --keychain-profile "AMT-Notarization"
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

После того как профиль `AMT-Notarization` создан и проверен, для каждого нового релиза достаточно:

```bash
cd deploy_mac/Standalone

pkgutil --check-signature EgoGig.pkg

cp -f EgoGig.pkg EgoGig-notarized.pkg

xcrun notarytool submit EgoGig-notarized.pkg \
  --keychain-profile "AMT-Notarization" \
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

В репозитории хранятся только эта инструкция и постоянные несекретные сведения о продукте/команде. Сам профиль `AMT-Notarization` хранится локально в Keychain.
