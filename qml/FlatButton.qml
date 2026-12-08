import QtQuick
import QtQuick.Controls.Basic

// 统一按钮：实心 / 描边两种，圆角 4px（参考 #1b7f4b 绿按钮、#c0392b 红按钮的观感）
Button {
    id: root

    property color baseColor: "#1b5e9c"
    property color textColor: "#ffffff"
    property bool outline: false

    implicitHeight: 32
    implicitWidth: Math.max(84, labelText.implicitWidth + 30)

    contentItem: Text {
        id: labelText
        text: root.text
        color: root.outline ? root.baseColor : root.textColor
        font.pixelSize: 13
        font.bold: !root.outline
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 4
        color: root.outline
               ? (root.hovered ? "#f2f6fb" : "#ffffff")
               : (root.hovered ? Qt.lighter(root.baseColor, 1.14) : root.baseColor)
        border.color: root.outline ? "#cbd8e4" : "transparent"
        border.width: root.outline ? 1 : 0
        opacity: root.enabled ? 1.0 : 0.45
        Behavior on color { ColorAnimation { duration: 90 } }
    }
}
