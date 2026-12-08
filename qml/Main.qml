import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ApplicationWindow {
    id: win
    visible: true
    width: 1220
    height: 800
    minimumWidth: 1020
    minimumHeight: 660
    title: "TCP/UDP 多设备通信监控平台"
    color: "#f7fafc"
    property int currentTab: initialTab

    // ------------------------------------------------------------------
    // 顶部标题区（参考 MultiThreadChatRoom 服务器界面：大标题 + 课程信息 + 状态）
    // ------------------------------------------------------------------
    header: Rectangle {
        height: 78
        color: "#ffffff"

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: "#d9e3ec"
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.topMargin: 12
            anchors.bottomMargin: 10
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Label {
                    text: "多设备通信监控平台 · 服务端"
                    font.pixelSize: 19
                    font.bold: true
                    color: "#1b5e9c"
                }

                Item { Layout.fillWidth: true }

                // 运行状态胶囊
                Rectangle {
                    implicitHeight: 26
                    radius: 13
                    implicitWidth: stateRow.implicitWidth + 26
                    color: backend.heartbeatTimeoutCount > 0 ? "#fdf3e3" : "#e8f5ee"
                    border.width: 1
                    border.color: backend.heartbeatTimeoutCount > 0 ? "#efd6ab" : "#cfe8db"

                    RowLayout {
                        id: stateRow
                        anchors.centerIn: parent
                        spacing: 6
                        StatusDot {
                            status: backend.heartbeatTimeoutCount > 0 ? "timeout" : "online"
                            scale: 0.82
                        }
                        Label {
                            text: backend.heartbeatTimeoutCount > 0
                                  ? "运行中 · " + backend.heartbeatTimeoutCount + " 台心跳超时"
                                  : "运行中"
                            font.pixelSize: 12
                            font.bold: true
                            color: backend.heartbeatTimeoutCount > 0 ? "#b9770e" : "#1b7f4b"
                        }
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: "课程设计 · 第 16 题 TCP/UDP 多设备通信监控平台    ｜    姓名：王鑫宇    学号：2024414300118    班级：24 级软件工程（卓越计划）1 班"
                font.pixelSize: 11
                color: "#5b6b7b"
                elide: Text.ElideRight
            }
        }
    }

    // ------------------------------------------------------------------
    // 主体：分段导航 + 页面栈
    // ------------------------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: "#ffffff"

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: "#e5ecf3"
            }

            // 自绘分段导航：紧凑左对齐，选中态用浅蓝底 + 下划线
            Row {
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4

                Repeater {
                    model: ["总览", "设备列表", "命令下发", "通信日志"]

                    delegate: Item {
                        width: 104
                        height: 34

                        Rectangle {
                            anchors.fill: parent
                            radius: 5
                            color: win.currentTab === index ? "#e9f1fa"
                                 : (navMouse.containsMouse ? "#f3f7fc" : "transparent")
                        }

                        Text {
                            anchors.centerIn: parent
                            text: modelData
                            font.pixelSize: 13
                            font.bold: win.currentTab === index
                            color: win.currentTab === index ? "#1b5e9c" : "#5b6b7b"
                        }

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: -1
                            height: 2
                            radius: 1
                            color: "#1b5e9c"
                            width: win.currentTab === index ? 46 : 0
                            Behavior on width { NumberAnimation { duration: 140 } }
                        }

                        MouseArea {
                            id: navMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.currentTab = index
                        }
                    }
                }
            }

            // 右侧「使用说明」按钮
            FlatButton {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                implicitHeight: 28
                implicitWidth: 96
                text: "使用说明"
                outline: true
                baseColor: "#5b6b7b"
                onClicked: helpDialog.open()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.topMargin: 12
            Layout.bottomMargin: 12

            OverviewPage { anchors.fill: parent; visible: win.currentTab === 0 }
            DevicesPage  { anchors.fill: parent; visible: win.currentTab === 1 }
            CommandsPage { anchors.fill: parent; visible: win.currentTab === 2 }
            LogsPage     { anchors.fill: parent; visible: win.currentTab === 3 }
        }
    }

    // ------------------------------------------------------------------
    // 底部统计条（参考设计：一行灰蓝条，全部为真实运行指标）
    // ------------------------------------------------------------------
    footer: Rectangle {
        height: 34
        color: "#eef4fa"

        Rectangle {
            anchors.top: parent.top
            width: parent.width
            height: 1
            color: "#d6e3f0"
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 11

            Label {
                text: "在线连接：" + backend.onlineCount
                font.pixelSize: 11
                color: "#29465e"
                font.bold: true
            }
            StatSep {}
            Label {
                text: "心跳正常 " + backend.heartbeatOkCount + " / 超时 " + backend.heartbeatTimeoutCount
                font.pixelSize: 11
                color: "#29465e"
            }
            StatSep {}
            Label {
                text: "已处理报文：" + backend.messageCount + "（收 " + backend.inboundCount + " · 发 " + backend.outboundCount + "）"
                font.pixelSize: 11
                color: "#29465e"
            }
            StatSep {}
            Label {
                text: "累计接入：" + backend.totalConnections + " · 峰值：" + backend.peakOnline
                font.pixelSize: 11
                color: "#29465e"
            }
            StatSep {}
            Label {
                text: "告警：" + backend.alarmCount
                font.pixelSize: 11
                color: backend.alarmCount > 0 ? "#c0392b" : "#29465e"
            }

            Item { Layout.fillWidth: true }

            Label {
                text: backend.serverInfo
                font.pixelSize: 11
                color: "#5b6b7b"
                elide: Text.ElideRight
                Layout.maximumWidth: 400
                horizontalAlignment: Text.AlignRight
            }
        }
    }

    component StatSep: Rectangle {
        width: 1
        height: 11
        color: "#c3d5e6"
    }

    // ------------------------------------------------------------------
    // 使用说明弹窗：把长段落收起来，界面保持干净
    // ------------------------------------------------------------------
    Dialog {
        id: helpDialog
        anchors.centerIn: parent
        width: Math.min(720, win.width - 80)
        height: Math.min(560, win.height - 100)
        modal: true
        padding: 0

        background: Rectangle {
            color: "#ffffff"
            radius: 8
            border.color: "#d9e3ec"
            border.width: 1
        }

        header: Rectangle {
            height: 48
            color: "transparent"
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                height: 1
                color: "#eef2f6"
            }
            Label {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: "使用说明"
                font.pixelSize: 15
                font.bold: true
                color: "#2c4a63"
            }
            Label {
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: "TCP 9000 · UDP 9001"
                font.pixelSize: 11
                color: "#8a97a4"
            }
        }

        contentItem: Flickable {
            clip: true
            contentWidth: width
            contentHeight: helpLabel.implicitHeight + 30
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {}

            Label {
                id: helpLabel
                x: 18
                y: 14
                width: parent.width - 52
                text: backend.helpText()
                font.family: "Microsoft YaHei"
                font.pixelSize: 12
                lineHeight: 1.45
                color: "#2c3e4d"
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            }
        }

        footer: Item {
            height: 52
            FlatButton {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                text: "关闭"
                baseColor: "#1b5e9c"
                onClicked: helpDialog.close()
            }
        }
    }
}
