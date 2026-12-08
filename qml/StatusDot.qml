import QtQuick

// 状态灯：在线绿 / 心跳超时橙 / 离线灰，带一圈淡光晕
Item {
    id: root

    // "online"（在线且心跳正常） / "timeout"（在线但心跳超时） / "offline"
    property string status: "offline"

    implicitWidth: 14
    implicitHeight: 14

    readonly property color dotColor: status === "online"  ? "#1b7f4b"
                                    : status === "timeout" ? "#b9770e"
                                                           : "#9aa8b5"

    Rectangle {
        anchors.centerIn: parent
        width: 14
        height: 14
        radius: 7
        color: root.dotColor
        opacity: 0.16
    }
    Rectangle {
        anchors.centerIn: parent
        width: 8
        height: 8
        radius: 4
        color: root.dotColor
    }
}
