import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Page {
    title: "命令下发"
    background: Item {}

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // ---------------- 下发表单 ----------------
        SectionCard {
            title: "下发命令"
            hint: "command 报文附带 ack_short，设备回 ACK 即完成闭环"
            Layout.fillWidth: true
            implicitHeight: 112

            RowLayout {
                anchors.fill: parent
                spacing: 10

                Label { text: "目标设备"; font.pixelSize: 12; color: "#5b6b7b" }
                ComboBox {
                    id: devCombo
                    Layout.preferredWidth: 190
                    implicitHeight: 32
                    font.pixelSize: 13
                    model: backend.deviceIds
                    onActivated: backend.selectedDeviceId = currentText

                    background: Rectangle {
                        radius: 4
                        color: "#ffffff"
                        border.width: 1
                        border.color: devCombo.activeFocus ? "#1b5e9c" : "#cbd8e4"
                    }
                    contentItem: Text {
                        leftPadding: 10
                        rightPadding: 24
                        text: devCombo.displayText.length > 0 ? devCombo.displayText : "（选择设备）"
                        font.pixelSize: 13
                        color: "#243746"
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    indicator: Label {
                        x: devCombo.width - width - 9
                        y: devCombo.topPadding + (devCombo.availableHeight - height) / 2
                        text: "▾"
                        font.pixelSize: 12
                        color: "#5b6b7b"
                    }
                }

                Label { text: "命令"; font.pixelSize: 12; color: "#5b6b7b" }
                ComboBox {
                    id: cmdCombo
                    Layout.preferredWidth: 168
                    implicitHeight: 32
                    font.pixelSize: 13
                    model: backend.commandTemplates()

                    background: Rectangle {
                        radius: 4
                        color: "#ffffff"
                        border.width: 1
                        border.color: cmdCombo.activeFocus ? "#1b5e9c" : "#cbd8e4"
                    }
                    contentItem: Text {
                        leftPadding: 10
                        rightPadding: 24
                        text: cmdCombo.displayText
                        font.pixelSize: 13
                        color: "#243746"
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    indicator: Label {
                        x: cmdCombo.width - width - 9
                        y: cmdCombo.topPadding + (cmdCombo.availableHeight - height) / 2
                        text: "▾"
                        font.pixelSize: 12
                        color: "#5b6b7b"
                    }
                }

                Label { text: "参数 (JSON)"; font.pixelSize: 12; color: "#5b6b7b" }
                TextField {
                    id: paramsField
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "{\"on\":true}"
                    placeholderText: "例如 {\"on\":true}"
                    font.pixelSize: 13
                    color: "#243746"
                    placeholderTextColor: "#9aa8b5"
                    leftPadding: 10
                    background: Rectangle {
                        radius: 4
                        color: "#ffffff"
                        border.width: 1
                        border.color: paramsField.activeFocus ? "#1b5e9c" : "#cbd8e4"
                    }
                }

                FlatButton {
                    text: "下发命令"
                    baseColor: "#1b7f4b"
                    implicitWidth: 104
                    onClicked: backend.sendCommand(backend.selectedDeviceId,
                                                   cmdCombo.currentText,
                                                   paramsField.text)
                }
            }
        }

        // ---------------- 命令记录 ----------------
        SectionCard {
            title: "命令记录"
            hint: backend.commands.length + " 条 · 应答窗口 " + backend.commandTimeoutSec + " 秒"
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // 表头
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    color: "#f4f8fc"
                    radius: 4

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 8
                        Label { text: "序号";     font.pixelSize: 11; color: "#5b6b7b"; Layout.preferredWidth: 70 }
                        Label { text: "设备";     font.pixelSize: 11; color: "#5b6b7b"; Layout.preferredWidth: 140 }
                        Label { text: "命令";     font.pixelSize: 11; color: "#5b6b7b"; Layout.preferredWidth: 150 }
                        Label { text: "状态";     font.pixelSize: 11; color: "#5b6b7b"; Layout.preferredWidth: 120 }
                        Label { text: "应答模板（复制后发给设备）"; font.pixelSize: 11; color: "#5b6b7b"; Layout.fillWidth: true }
                        Label { text: "";         font.pixelSize: 11; Layout.preferredWidth: 84 }
                    }
                }

                ListView {
                    id: cmdList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    topMargin: 6
                    model: backend.commands
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 40
                        radius: 4
                        color: modelData.status === "ok" ? "#f2fbf7"
                             : modelData.status === "timeout" ? "#fdf5f4" : "#fdfaf2"
                        border.width: 1
                        border.color: modelData.status === "ok" ? "#d6efe3"
                             : modelData.status === "timeout" ? "#f3d9d4" : "#f2e6c9"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8

                            Label {
                                text: "seq=" + modelData.seq
                                font.family: "Consolas"
                                font.pixelSize: 12
                                color: "#243746"
                                Layout.preferredWidth: 70
                            }
                            Label {
                                text: modelData.deviceId
                                font.pixelSize: 12
                                color: "#243746"
                                elide: Text.ElideRight
                                Layout.preferredWidth: 140
                            }
                            Label {
                                text: modelData.name
                                font.family: "Consolas"
                                font.pixelSize: 12
                                color: "#2c4a63"
                                elide: Text.ElideRight
                                Layout.preferredWidth: 150
                            }

                            Rectangle {
                                Layout.preferredWidth: 108
                                Layout.preferredHeight: 22
                                radius: 11
                                color: modelData.status === "ok" ? "#e1f5ee"
                                     : modelData.status === "timeout" ? "#fbeceb" : "#fdf3e3"
                                Label {
                                    anchors.centerIn: parent
                                    text: modelData.status === "pending"
                                          ? "等待应答"
                                          : (modelData.status === "ok" ? "已应答" : "超时未应答")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: modelData.status === "ok" ? "#1b7f4b"
                                         : modelData.status === "timeout" ? "#c0392b" : "#b9770e"
                                }
                            }

                            Label {
                                text: backend.ackTemplate(modelData.seq)
                                font.family: "Consolas"
                                font.pixelSize: 12
                                color: "#1b5e9c"
                                Layout.fillWidth: true
                            }

                            FlatButton {
                                text: "复制"
                                outline: true
                                baseColor: "#1b5e9c"
                                implicitHeight: 24
                                implicitWidth: 72
                                enabled: modelData.status === "pending"
                                onClicked: backend.copyToClipboard(backend.ackTemplate(modelData.seq))
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: cmdList.count === 0
                        text: "还没有下发过命令"
                        font.pixelSize: 12
                        color: "#9aa8b5"
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: "设备收到 command 后回复 ack（手机可只发「ACK 序号」），状态立即变为「已应答」；"
                  + backend.commandTimeoutSec + " 秒内未应答自动标记超时并计入告警。"
            font.pixelSize: 11
            color: "#8a97a4"
            wrapMode: Text.WordWrap
        }
    }
}
