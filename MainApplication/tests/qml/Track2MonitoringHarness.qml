import QtQuick
import "../../qml" as App

Item {
    width: 320
    height: 350

    App.Track2VolumeControl {
        x: 16
        y: 8
        height: parent.height - 16
        dualMono: monitoringCore.track2DualMono
        value: monitoringCore.track2Volume
        muted: monitoringCore.track2Muted
        leftEnabled: monitoringCore.track2LEnabled
        rightEnabled: monitoringCore.track2REnabled
        monoLeftVolume: monitoringCore.track2MonoLeftVolume
        monoRightVolume: monitoringCore.track2MonoRightVolume
        monoLeftMuted: monitoringCore.track2MonoLeftMuted
        monoRightMuted: monitoringCore.track2MonoRightMuted
        onMixModeRequested: value => monitoringCore.track2DualMono = value
    }
}
