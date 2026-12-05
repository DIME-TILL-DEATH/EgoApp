import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: _main

    visible: true
    width: 760
    height: 560
    minimumWidth: 620
    minimumHeight: 460
    title: qsTr("WAV Converter")

    property bool _converting: false
    property int _fileCount: 0
    property int _convertedCount: 0
    property int _failedCount: 0
    property var _fileErrors: []

    Settings {
        category: "General"
        property alias x: _main.x
        property alias y: _main.y
        property alias width: _main.width
        property alias height: _main.height
        property alias fileFolder: _sourceDialog.currentFolder
        property alias destFolder: _destinationDialog.currentFolder
        property alias filePrefix: _prefixField.text
        property alias fileSuffix: _suffixField.text
        property alias maxFileSize: _maxFileSizeField.text
        property alias overwriteExisting: _overwriteCheck.checked
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: qsTr("Source audio files")
                font.bold: true
            }

            Item {
                Layout.fillWidth: true
            }

            Button {
                id: _selectSourceButton
                text: qsTr("Add files…")
                enabled: !_main._converting
                onClicked: _sourceDialog.open()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 120
            color: palette.alternateBase
            border.color: palette.mid
            radius: 4

            ListView {
                id: _sourceList
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                model: _sourceModel
                spacing: 4

                delegate: Label {
                    required property string fileName
                    width: _sourceList.width
                    text: fileName
                    elide: Text.ElideMiddle
                }

                ScrollBar.vertical: ScrollBar {}
            }

            Label {
                anchors.centerIn: parent
                visible: _sourceModel.count === 0
                text: qsTr("No source files selected")
                color: palette.placeholderText
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: qsTr("Destination folder")
            }

            TextField {
                id: _destinationField
                Layout.fillWidth: true
                text: _core.defaultDestinationPath()
                readOnly: true
            }

            Button {
                text: qsTr("Choose…")
                enabled: !_main._converting
                onClicked: _destinationDialog.open()
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 8
            rowSpacing: 8

            Label {
                text: qsTr("Prefix")
            }

            TextField {
                id: _prefixField
                Layout.fillWidth: true
                text: "_"
                enabled: !_main._converting
            }

            Label {
                text: qsTr("Suffix")
            }

            TextField {
                id: _suffixField
                Layout.fillWidth: true
                text: "_"
                enabled: !_main._converting
            }

            Label {
                text: qsTr("Maximum file size (bytes)")
            }

            TextField {
                id: _maxFileSizeField
                Layout.fillWidth: true
                text: "30000"
                enabled: !_main._converting
                validator: RegularExpressionValidator {
                    regularExpression: /^[0-9]+$/
                }
            }

            Label {
                Layout.columnSpan: 2
                Layout.fillWidth: true
                text: qsTr("0 = unlimited")
                color: palette.placeholderText
                horizontalAlignment: Text.AlignRight
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Label {
                text: qsTr("Output format: 44.1 kHz, 16-bit, stereo")
                color: palette.placeholderText
            }

            Item {
                Layout.fillWidth: true
            }

            CheckBox {
                id: _overwriteCheck
                text: qsTr("Overwrite existing files")
                enabled: !_main._converting
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Button {
                id: _startButton
                Layout.fillWidth: true
                text: qsTr("Start conversion")
                enabled: !_main._converting && _sourceModel.count > 0
                onClicked: {
                    const maxSize = Number(_maxFileSizeField.text);
                    if (!Number.isSafeInteger(maxSize) || maxSize < 0) {
                        _errorDialog.text = qsTr("Maximum file size must be a non-negative integer.");
                        _errorDialog.open();
                        return;
                    }
                    if (!_core.setDestinationPath(_destinationField.text))
                        return;
                    if (!_core.setOutputFormat(44100, 16, 2, maxSize))
                        return;
                    if (!_core.setPrefixSuffix(_prefixField.text, _suffixField.text))
                        return;
                    if (!_core.setOverwriteExisting(_overwriteCheck.checked))
                        return;

                    const files = [];
                    for (let index = 0; index < _sourceModel.count; ++index)
                        files.push(_sourceModel.get(index).fileName);
                    _main._fileCount = files.length;
                    _main._convertedCount = 0;
                    _main._failedCount = 0;
                    _main._fileErrors = [];
                    _progressBar.value = 0;
                    _progressBar.to = files.length;
                    _main._converting = true;
                    _core.startConvert(files);
                }
            }

            Button {
                text: qsTr("Cancel")
                enabled: _main._converting
                onClicked: _core.cancel()
            }
        }

        ProgressBar {
            id: _progressBar
            Layout.fillWidth: true
            from: 0
            to: 1
            value: 0
            visible: _main._converting
        }
    }

    Component.onCompleted: {
        const savedDestination = _core.localFilePath(_destinationDialog.currentFolder);
        if (savedDestination.length > 0)
            _destinationField.text = savedDestination;
    }

    FileDialog {
        id: _sourceDialog
        title: qsTr("Select source audio files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("WAV files (*.wav)"), qsTr("All files (*.*)")]

        onAccepted: {
            for (const url of selectedFiles) {
                const localPath = _core.localFilePath(url);
                if (localPath.length === 0)
                    continue;
                let alreadyAdded = false;
                for (let index = 0; index < _sourceModel.count; ++index) {
                    if (_sourceModel.get(index).fileName === localPath) {
                        alreadyAdded = true;
                        break;
                    }
                }
                if (!alreadyAdded)
                    _sourceModel.append({
                        fileName: localPath
                    });
            }
        }
    }

    FolderDialog {
        id: _destinationDialog
        title: qsTr("Choose destination folder")
        currentFolder: _core.defaultDestinationUrl()

        onAccepted: {
            const localPath = _core.localFilePath(selectedFolder);
            if (localPath.length > 0)
                _destinationField.text = localPath;
        }
    }

    MessageDialog {
        id: _resultDialog
        title: qsTr("Conversion results")
        text: {
            let summary = qsTr("Converted files: %1\nNot converted files: %2").arg(_main._convertedCount).arg(_main._failedCount);
            if (_main._fileErrors.length > 0)
                summary += "\n\n" + qsTr("Errors:") + "\n" + _main._fileErrors.join("\n");
            return summary;
        }
    }

    MessageDialog {
        id: _errorDialog
        title: qsTr("Error")
        buttons: MessageDialog.Ok
    }

    ListModel {
        id: _sourceModel
    }

    Connections {
        target: _core

        function onFileConverted(fileName) {
            for (let index = _sourceModel.count - 1; index >= 0; --index) {
                if (_sourceModel.get(index).fileName === fileName)
                    _sourceModel.remove(index);
            }
            ++_main._convertedCount;
        }

        function onFileFailed(fileName, error) {
            ++_main._failedCount;
            _main._fileErrors = _main._fileErrors.concat([qsTr("%1: %2").arg(fileName).arg(error)]);
        }

        function onProgressChanged(completed, total) {
            _progressBar.to = total;
            _progressBar.value = completed;
        }

        function onOperationFinished(convertedCount, failedCount, wasCancelled) {
            _main._convertedCount = convertedCount;
            _main._failedCount = failedCount;
            _main._converting = false;
            if (wasCancelled)
                _main._fileErrors = [qsTr("Conversion cancelled.")].concat(_main._fileErrors);
            _resultDialog.open();
        }

        function onErrorOccurred(description) {
            _errorDialog.text = description;
            _errorDialog.open();
        }
    }
}
