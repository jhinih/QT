import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs

Page {
    id: page
    title: "通信日志"
    background: Item {}

    // 导出反馈：CSV 是写到磁盘的，界面不提示等于「点了没反应」，
    // 所以点击后立刻出一行状态条，写明成功/失败、条数与落地路径，5 秒后自动收起。
    property string exportMsg: ""
    property bool   exportOk: true

    Timer {
        id: exportHintTimer
        interval: 5000
        onTriggered: page.exportMsg = ""
    }

    Connections {
        target: backend
        function onExportDone(ok, path, rows) {
            page.exportOk = ok
            page.exportMsg = ok
                ? "已导出 " + rows + " 条报文 → " + path
                : "导出失败：无法写入 " + path
            exportHintTimer.restart()
        }
    }

    // 标准「另存为」流程：保存位置由用户在系统对话框里决定，
    // 默认目录是「文档」，默认文件名带时间戳，连续导出不会互相覆盖。
    FileDialog {
        id: exportDialog
        title: "导出报文为 CSV"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV 文件 (*.csv)", "所有文件 (*)"]
        defaultSuffix: "csv"
        currentFolder: backend.defaultExportFolder()
        selectedFile: backend.defaultExportFile()

        onAccepted: {
            page.exportOk = true
            page.exportMsg = "正在导出…"
            exportHintTimer.restart()
            backend.exportCsvTo(selectedFile)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        SectionCard {
            title: "报文日志"
            hint: logList.count + " 条记录 · 可导出 CSV"
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 8

                // 过滤栏
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: "过滤"
                        font.pixelSize: 12
                        color: "#5b6b7b"
                    }
                    TextField {
                        id: filterField
                        Layout.fillWidth: true
                        implicitHeight: 32
                        placeholderText: "按设备 ID / 消息类型 / 报文内容过滤，如 pc-01 或 command"
                        font.pixelSize: 13
                        color: "#243746"
                        placeholderTextColor: "#9aa8b5"
                        leftPadding: 10
                        onTextChanged: backend.logFilter = text
                        background: Rectangle {
                            radius: 4
                            color: "#ffffff"
                            border.width: 1
                            border.color: filterField.activeFocus ? "#1b5e9c" : "#cbd8e4"
                        }
                    }
                    Label {
                        text: logList.count + " 条显示"
                        font.pixelSize: 11
                        color: "#8a97a4"
                        Layout.preferredWidth: 76
                        horizontalAlignment: Text.AlignRight
                    }
                    FlatButton {
                        text: "导出 CSV"
                        baseColor: "#1b5e9c"
                        implicitWidth: 104
                        // 打开系统「另存为」对话框，位置由用户自己选
                        onClicked: {
                            exportDialog.currentFolder = backend.defaultExportFolder()
                            exportDialog.selectedFile = backend.defaultExportFile()
                            exportDialog.open()
                        }
                    }
                }

                // 导出结果提示条（成功绿 / 失败红），路径可选中复制
                Rectangle {
                    visible: page.exportMsg.length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 30 : 0
                    radius: 4
                    color: page.exportOk ? "#f2fbf7" : "#fdf5f4"
                    border.width: 1
                    border.color: page.exportOk ? "#c7e8d8" : "#f0cfcb"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 6
                        spacing: 8

                        Label {
                            text: page.exportOk ? "✓" : "!"
                            font.pixelSize: 12
                            font.bold: true
                            color: page.exportOk ? "#1b7f4b" : "#c0392b"
                        }
                        Label {
                            Layout.fillWidth: true
                            text: page.exportMsg
                            font.pixelSize: 11
                            color: page.exportOk ? "#1b7f4b" : "#c0392b"
                            elide: Text.ElideMiddle
                        }
                        // 直接在系统文件管理器里定位到导出的 CSV，省得用户自己找目录
                        Label {
                            visible: page.exportOk && page.exportMsg.indexOf("已导出") === 0
                            text: "打开所在文件夹"
                            font.pixelSize: 11
                            font.underline: true
                            color: "#1b5e9c"
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.revealExportFile()
                            }
                        }
                    }
                }

                // 深色日志区
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 5
                    color: "#101b26"
                    border.color: "#2a3b4a"
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 0
                        spacing: 0

                        // 列头
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 26
                            color: "#16232f"
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 1
                                color: "#243341"
                            }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 10
                                Label { text: "时间";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.preferredWidth: 92 }
                                Label { text: "方向";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.preferredWidth: 34 }
                                Label { text: "链路";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.preferredWidth: 58 }
                                Label { text: "设备";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.preferredWidth: 118 }
                                Label { text: "类型";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.preferredWidth: 96 }
                                Label { text: "报文";     font.family: "Consolas"; font.pixelSize: 10; color: "#6f8798"; Layout.fillWidth: true }
                            }
                        }

                        ListView {
                            id: logList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: backend.logModel
                            boundsBehavior: Flickable.StopAtBounds
                            onCountChanged: positionViewAtEnd()
                            ScrollBar.vertical: ScrollBar {}

                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 26
                                color: model.level === "warn"
                                       ? "#2a1f1f"
                                       : (index % 2 === 0 ? "#101b26" : "#0d1720")

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 10

                                    Label {
                                        text: model.time
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: "#7e93a6"
                                        Layout.preferredWidth: 92
                                    }
                                    Label {
                                        text: model.direction === "in" ? "◀ 收" : "▶ 发"
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: model.direction === "in" ? "#7fd6a8" : "#8fc4ea"
                                        Layout.preferredWidth: 34
                                    }
                                    Label {
                                        text: model.transport
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: "#9fb3c4"
                                        Layout.preferredWidth: 58
                                    }
                                    Label {
                                        text: model.deviceId
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: "#d6e6f2"
                                        elide: Text.ElideRight
                                        Layout.preferredWidth: 118
                                    }
                                    Label {
                                        text: model.msgType
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: model.level === "warn" ? "#ff9b9b" : "#e8c07d"
                                        elide: Text.ElideRight
                                        Layout.preferredWidth: 96
                                    }
                                    Label {
                                        text: model.raw
                                        font.family: "Consolas"
                                        font.pixelSize: 11
                                        color: model.level === "warn" ? "#ffb3b3" : "#c8e0d0"
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: logList.count === 0
                                text: "暂无报文"
                                font.family: "Consolas"
                                font.pixelSize: 12
                                color: "#5f7a8a"
                            }
                        }
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: "所有收发报文实时写入 monitor.db（messages 表）；"
                  + "「导出 CSV」会弹系统另存为对话框，保存位置自己选（默认在「文档」，文件名带时间戳）。"
            font.pixelSize: 11
            color: "#8a97a4"
            wrapMode: Text.WordWrap
        }
    }
}
