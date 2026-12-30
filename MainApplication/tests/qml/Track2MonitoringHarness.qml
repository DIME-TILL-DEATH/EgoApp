import QtQuick
import "../../qml" as App

Item {
    width: 320
    height: 350

    App.TrackVolumeControl {
        id: track1Control
        trackNumber: 1
        x: 16
        y: 8
        height: parent.height - 16
        dualMono: monitoringCore.track1DualMono
        value: monitoringCore.track1Volume
        muted: monitoringCore.track1Muted
        leftEnabled: monitoringCore.track1LEnabled
        rightEnabled: monitoringCore.track1REnabled
        monoLeftVolume: monitoringCore.track1MonoLeftVolume
        monoRightVolume: monitoringCore.track1MonoRightVolume
        monoLeftMuted: monitoringCore.track1MonoLeftMuted
        monoRightMuted: monitoringCore.track1MonoRightMuted
        onMixModeRequested: value => monitoringCore.track1DualMono = value
    }

    App.TrackVolumeControl {
        id: track2Control
        trackNumber: 2
        x: track1Control.x + track1Control.width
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
