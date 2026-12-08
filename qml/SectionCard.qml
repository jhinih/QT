import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 统一卡片容器：白底、细边框、圆角，标题小字加粗（参考 MultiThreadChatRoom 的 GroupBox 视觉）
// 用法：
//   SectionCard {
//       title: "在线设备"
//       hint: "3 台"
//       ColumnLayout { anchors.fill: parent ... }
//   }
Rectangle {
    id: card

    property string title: ""
    property string hint: ""
    property int headerHeight: 34
    property int padding: 12

    default property alias contentData: body.data

    color: "#ffffff"
    radius: 7
    border.color: "#d9e3ec"
    border.width: 1
    implicitHeight: 120

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: card.padding
        anchors.topMargin: 6
        spacing: 6

        // ---- 标题行 ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: card.title.length > 0 ? 26 : 0
            visible: card.title.length > 0

            Rectangle {   // 标题左侧竖条
                width: 3
                height: 13
                radius: 2
                color: "#1b5e9c"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
            }
            Label {
                text: card.title
                anchors.left: parent.left
                anchors.leftMargin: 9
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 13
                font.bold: true
                color: "#2c4a63"
            }
            Label {
                text: card.hint
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 11
                color: "#8a97a4"
                visible: card.hint.length > 0
                elide: Text.ElideRight
                width: Math.min(implicitWidth, parent.width * 0.6)
                horizontalAlignment: Text.AlignRight
            }
        }

        // ---- 内容区 ----
        Item {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
