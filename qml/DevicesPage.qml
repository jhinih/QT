import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Page {
    id: page
    title: "设备列表"
    background: Item {}

    // 选中设备的最近报文（跟随 statsChanged 刷新）
    property var recentRows: []

    function reloadRecent() {
        if (backend.selectedDeviceId.length === 0) {
            recentRows = []
            return
        }
        recentRows = backend.deviceLogs(backend.selectedDeviceId, 30)
    }

    Component.onCompleted: reloadRecent()

    // 切换设备立即刷新；运行中每 900ms 轻量刷新一次（避免每帧重建列表）
    Connections {
        target: backend
        function onSelectedDeviceChanged() { page.reloadRecent() }
    }
    Timer {
        interval: 900
        running: true
        repeat: true
        onTriggered: page.reloadRecent()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        // ---------------- 设备列表 ----------------
        SectionCard {
            title: "设备列表"
            hint: backend.onlineCount + " 台在线 / 共 " + backend.deviceIds.length + " 台"
            Layout.preferredWidth: 420
            Layout.fillHeight: true

            ListView {
                id: devList
                anchors.fill: parent
                clip: true
                model: backend.deviceModel
                spacing: 5
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    width: ListView.view.width
                    height: 58
                    radius: 5
                    readonly property bool selected: backend.selectedDeviceId === model.deviceId
                    color: selected ? "#e9f1fa" : (devMouse.containsMouse ? "#f4f8fc" : "#fbfdff")
                    border.width: 1
                    border.color: selected ? "#9cc3e5" : "#eef2f6"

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
                                text: model.type + "  ·  " + model.transport + "  ·  " + model.address
                                font.pixelSize: 11
                                color: "#8a97a4"
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        ColumnLayout {
                            spacing: 0
                            Label {
                                text: model.msgCount + " 条"
                                font.pixelSize: 12
                                color: "#2c4a63"
                                horizontalAlignment: Text.AlignRight
                                Layout.fillWidth: true
                            }
                            Label {
                                text: model.heartbeatTimedOut
                                      ? "心跳超时"
                                      : "心跳 " + model.heartbeatCount + " 次"
                                font.pixelSize: 10
                                color: model.heartbeatTimedOut ? "#b9770e" : "#8a97a4"
                                horizontalAlignment: Text.AlignRight
                                Layout.fillWidth: true
                            }
                        }
                    }

                    MouseArea {
                        id: devMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: backend.selectedDeviceId = model.deviceId
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: devList.count === 0
                    text: "暂无设备接入"
                    font.pixelSize: 12
                    color: "#9aa8b5"
                }
            }
        }

        // ---------------- 设备详情 ----------------
        SectionCard {
            title: "设备详情"
            hint: backend.selectedDeviceId.length > 0 ? backend.selectedDeviceId : "未选择"
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // 头部：设备 ID + 状态徽章
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: backend.selectedDeviceId.length > 0
                              ? backend.selectedDeviceId
                              : "（点击左侧设备查看详情）"
                        font.pixelSize: 19
                        font.bold: true
                        color: backend.selectedDeviceId.length > 0 ? "#1b5e9c" : "#9aa8b5"
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.preferredHeight: 24
                        Layout.preferredWidth: implicitWidth
                        radius: 12
                        implicitWidth: badgeText.implicitWidth + 22
                        visible: backend.selectedDeviceId.length > 0
                        color: backend.selectedDevice.heartbeatState === "ok" ? "#e8f5ee"
                             : backend.selectedDevice.heartbeatState === "timeout" ? "#fdf3e3" : "#f1f3f5"
                        border.width: 1
                        border.color: backend.selectedDevice.heartbeatState === "ok" ? "#cfe8db"
                             : backend.selectedDevice.heartbeatState === "timeout" ? "#efd6ab" : "#e0e5ea"
                        Label {
                            id: badgeText
                            anchors.centerIn: parent
                            text: backend.selectedDevice.heartbeatState === "ok" ? "在线 · 心跳正常"
                                : backend.selectedDevice.heartbeatState === "timeout" ? "在线 · 心跳超时" : "离线"
                            font.pixelSize: 11
                            font.bold: true
                            color: backend.selectedDevice.heartbeatState === "ok" ? "#1b7f4b"
                                 : backend.selectedDevice.heartbeatState === "timeout" ? "#b9770e" : "#7b8794"
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#eef2f6" }

                // 字段表
                GridLayout {
                    Layout.fillWidth: true
                    columns: 4
                    columnSpacing: 14
                    rowSpacing: 7

                    Label { text: "名称";     font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.name || "-"; font.pixelSize: 13; color: "#243746"; Layout.preferredWidth: 120; elide: Text.ElideRight }
                    Label { text: "类型";     font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.type || "-"; font.pixelSize: 13; color: "#243746"; Layout.fillWidth: true; elide: Text.ElideRight }

                    Label { text: "接入方式"; font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.transport || "-"; font.pixelSize: 13; color: "#243746" }
                    Label { text: "对端地址"; font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.address || "-"; font.pixelSize: 13; color: "#243746"; Layout.fillWidth: true; elide: Text.ElideRight }

                    Label { text: "最新温度"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: backend.selectedDevice.temp !== undefined
                              ? backend.selectedDevice.temp.toFixed(1) + " °C" : "-"
                        font.pixelSize: 13
                        color: "#243746"
                    }
                    Label { text: "信号强度"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: backend.selectedDevice.rssi !== undefined && backend.selectedDevice.rssi !== 0
                              ? backend.selectedDevice.rssi + " dBm" : "-"
                        font.pixelSize: 13
                        color: "#243746"
                        Layout.fillWidth: true
                    }

                    Label { text: "消息计数"; font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: (backend.selectedDevice.msgCount || 0) + " 条"; font.pixelSize: 13; color: "#243746" }
                    Label { text: "最后活跃"; font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.lastSeen || "-"; font.pixelSize: 13; color: "#243746"; Layout.fillWidth: true }

                    Label { text: "心跳次数"; font.pixelSize: 11; color: "#8a97a4" }
                    Label {
                        text: (backend.selectedDevice.heartbeatCount || 0) + " 次"
                        font.pixelSize: 13
                        color: "#1b7f4b"
                        font.bold: true
                    }
                    Label { text: "最近心跳"; font.pixelSize: 11; color: "#8a97a4" }
                    Label { text: backend.selectedDevice.lastHeartbeat || "-"; font.pixelSize: 13; color: "#243746"; Layout.fillWidth: true }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#eef2f6" }

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: "该设备最近报文"
                        font.pixelSize: 12
                        font.bold: true
                        color: "#2c4a63"
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: page.recentRows.length + " 条"
                        font.pixelSize: 11
                        color: "#8a97a4"
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 120
                    radius: 5
                    color: "#101b26"
                    border.color: "#2a3b4a"
                    border.width: 1

                    ListView {
                        id: devLogView
                        anchors.fill: parent
                        anchors.margins: 8
                        clip: true
                        model: page.recentRows
                        boundsBehavior: Flickable.StopAtBounds
                        onCountChanged: positionViewAtEnd()
                        ScrollBar.vertical: ScrollBar {}

                        delegate: Text {
                            width: ListView.view.width
                            text: modelData.time + "  "
                                  + (modelData.direction === "in" ? "收" : "发") + "  "
                                  + modelData.msgType + "  "
                                  + modelData.raw
                            font.family: "Consolas"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            color: modelData.level === "warn"
                                   ? "#ff9b9b"
                                   : (modelData.direction === "in" ? "#9fd8b8" : "#8fc4ea")
                            padding: 2
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: devLogView.count === 0
                            text: backend.selectedDeviceId.length > 0 ? "该设备暂无报文" : "请先选择设备"
                            font.pixelSize: 12
                            color: "#5f7a8a"
                        }
                    }
                }
            }
        }
    }
}
