import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Page {
    title: "总览"
    background: Item {}

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // ---------- 四张统计卡 ----------
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 12

            StatCard {
                Layout.fillWidth: true
                label: "在线设备"
                value: "" + backend.onlineCount
                unit: "台"
                accent: "#1b7f4b"
                hint: "峰值并发 " + backend.peakOnline + " 台"
            }
            StatCard {
                Layout.fillWidth: true
                label: "心跳超时"
                value: "" + backend.heartbeatTimeoutCount
                unit: "台"
                accent: backend.heartbeatTimeoutCount > 0 ? "#b9770e" : "#8a97a4"
                hint: backend.heartbeatTimeoutSec + " 秒无报文即标记"
            }
            StatCard {
                Layout.fillWidth: true
                label: "累计报文"
                value: "" + backend.messageCount
                unit: "条"
                accent: "#1b5e9c"
                hint: "收 " + backend.inboundCount + " · 发 " + backend.outboundCount
            }
            StatCard {
                Layout.fillWidth: true
                label: "告警 / 异常"
                value: "" + backend.alarmCount
                unit: "次"
                accent: backend.alarmCount > 0 ? "#c0392b" : "#8a97a4"
                hint: "非法报文 · 心跳 · 命令超时"
            }
        }

        // ---------- 在线设备 + 实时报文流 ----------
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            SectionCard {
                title: "在线设备"
                hint: backend.onlineCount + " / " + backend.deviceIds.length + " 台在线"
                Layout.preferredWidth: 336
                Layout.fillHeight: true

                ListView {
                    id: onlineList
                    anchors.fill: parent
                    clip: true
                    model: backend.deviceModel
                    spacing: 6
                    boundsBehavior: Flickable.StopAtBounds

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 54
                        radius: 5
                        color: mouse.containsMouse ? "#f4f8fc" : "#fbfdff"
                        border.width: 1
                        border.color: "#eef2f6"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 8

                            StatusDot {
                                status: model.status === "offline"
                                        ? "offline"
                                        : (model.heartbeatTimedOut ? "timeout" : "online")
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    text: model.deviceId
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: "#243746"
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: model.transport + "  ·  " + (model.address.length > 0 ? model.address : "-")
                                    font.pixelSize: 11
                                    color: "#8a97a4"
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            ColumnLayout {
                                spacing: 0
                                Layout.alignment: Qt.AlignRight
                                Label {
                                    text: model.msgCount + " 条"
                                    font.pixelSize: 12
                                    color: "#2c4a63"
                                    horizontalAlignment: Text.AlignRight
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: model.heartbeatTimedOut ? "心跳超时" : "心跳 " + model.heartbeatCount
                                    font.pixelSize: 10
                                    color: model.heartbeatTimedOut ? "#b9770e" : "#8a97a4"
                                    horizontalAlignment: Text.AlignRight
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        MouseArea {
                            id: mouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: backend.selectedDeviceId = model.deviceId
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: onlineList.count === 0
                        text: "暂无设备\n双击 DeviceSimulator.exe 或手机连接 TCP 端口"
                        horizontalAlignment: Text.AlignHCenter
                        font.pixelSize: 12
                        color: "#9aa8b5"
                        lineHeight: 1.5
                    }
                }
            }

            SectionCard {
                title: "实时报文流"
                hint: flowView.count + " 条 · 自动滚动"
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    anchors.fill: parent
                    radius: 5
                    color: "#101b26"
                    border.color: "#2a3b4a"
                    border.width: 1

                    ListView {
                        id: flowView
                        anchors.fill: parent
                        anchors.margins: 8
                        clip: true
                        model: backend.logModel
                        cacheBuffer: 400
                        boundsBehavior: Flickable.StopAtBounds
                        onCountChanged: positionViewAtEnd()

                        ScrollBar.vertical: ScrollBar {}

                        delegate: Text {
                            width: ListView.view.width
                            text: model.time + "  "
                                  + (model.direction === "in" ? "收" : "发") + "  "
                                  + model.deviceId + "  "
                                  + model.msgType + "  "
                                  + model.raw
                            font.family: "Consolas"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            color: model.level === "warn"
                                   ? "#ff9b9b"
                                   : (model.direction === "in" ? "#9fd8b8" : "#8fc4ea")
                            padding: 2
                        }
                    }
                }
            }
        }

        // ---------- 服务接入信息 ----------
        SectionCard {
            title: "服务接入信息"
            hint: "切换设备/命令请用上方导航"
            Layout.fillWidth: true
            implicitHeight: 122

            RowLayout {
                anchors.fill: parent
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { text: "TCP 监听端口"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: "" + backend.tcpPort
                        font.family: "Consolas"
                        font.pixelSize: 20
                        font.bold: true
                        color: "#1b5e9c"
                    }
                    Label {
                        text: "手机 / PC 客户端连接 PC-IP:" + backend.tcpPort
                        font.pixelSize: 11
                        color: "#5b6b7b"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; Layout.topMargin: 8; Layout.bottomMargin: 8; color: "#eef2f6" }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { text: "UDP 广播发现"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: "" + backend.udpPort
                        font.family: "Consolas"
                        font.pixelSize: 20
                        font.bold: true
                        color: "#1b5e9c"
                    }
                    Label {
                        text: "发送 discover 即回 discover_reply"
                        font.pixelSize: 11
                        color: "#5b6b7b"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; Layout.topMargin: 8; Layout.bottomMargin: 8; color: "#eef2f6" }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { text: "心跳超时阈值"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: backend.heartbeatTimeoutSec + " s"
                        font.family: "Consolas"
                        font.pixelSize: 20
                        font.bold: true
                        color: "#1b7f4b"
                    }
                    Label {
                        text: "超时只标记告警，不判离线"
                        font.pixelSize: 11
                        color: "#5b6b7b"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; Layout.topMargin: 8; Layout.bottomMargin: 8; color: "#eef2f6" }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { text: "报文协议"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: "JSON"
                        font.family: "Consolas"
                        font.pixelSize: 20
                        font.bold: true
                        color: "#1b5e9c"
                    }
                    Label {
                        text: "行定帧 + 短指令 REG / T / HB / E / ACK"
                        font.pixelSize: 10
                        color: "#8a97a4"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }
}
