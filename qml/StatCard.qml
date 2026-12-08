import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 统计卡：左侧色条 + 大数字 + 说明（参考服务器界面顶部数字卡）
Rectangle {
    id: root

    property string label: ""
    property string value: "0"
    property string unit: ""
    property string hint: ""
    property color accent: "#1b5e9c"

    implicitHeight: 88
    color: "#ffffff"
    radius: 7
    border.color: "#d9e3ec"
    border.width: 1

    Rectangle {   // 左侧强调色条
        width: 3
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 11
        radius: 2
        color: root.accent
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        anchors.leftMargin: 22
        spacing: 0

        Label {
            text: root.label
            font.pixelSize: 12
            color: "#5b6b7b"
            Layout.fillWidth: true
            elide: Text.ElideRight
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 2
            spacing: 4
            Label {
                text: root.value
                font.pixelSize: 27
                font.bold: true
                color: root.accent
            }
            Label {
                text: root.unit
                font.pixelSize: 12
                color: "#8a97a4"
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 5
                visible: root.unit.length > 0
            }
            Item { Layout.fillWidth: true }
        }

        Label {
            text: root.hint
            font.pixelSize: 11
            color: "#8a97a4"
            visible: root.hint.length > 0
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}
