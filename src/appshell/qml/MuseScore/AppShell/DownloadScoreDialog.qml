/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.AppShell

StyledDialogView {
    id: root

    title: qsTrc("appshell/download", "Download from MuseScore.com")

    contentWidth: 560
    contentHeight: content.implicitHeight
    margins: 24

    property string selectedType: "midi"

    function startDownload() {
        statusLabel.text = ""
        downloadModel.start(urlField.currentText, root.selectedType)
    }

    DownloadScoreModel {
        id: downloadModel

        onDownloadFinished: function(ok, message, filePath) {
            if (ok) {
                root.ret = { errcode: 0, value: filePath }
                root.hide()
                return
            }

            statusLabel.text = message
        }
    }

    ColumnLayout {
        id: content

        anchors.fill: parent
        spacing: 16

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("appshell/download",
                        "Paste a score link from musescore.com. It will be downloaded and opened in Notera.")
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }

        TextInputField {
            id: urlField

            Layout.fillWidth: true

            hint: qsTrc("appshell/download", "https://musescore.com/user/…/scores/…")
            currentText: ""

            onTextEdited: function(newTextValue) {
                currentText = newTextValue
            }

            onAccepted: {
                root.startDownload()
            }
        }

        FlatRadioButtonList {
            Layout.fillWidth: true

            currentValue: root.selectedType
            accessibleName: qsTrc("appshell/download", "File type")

            model: [
                { value: "midi", text: qsTrc("appshell/download", "MIDI") },
                { value: "mp3", text: qsTrc("appshell/download", "MP3") },
                { value: "pdf", text: qsTrc("appshell/download", "PDF") }
            ]

            onToggled: function(newValue) {
                root.selectedType = newValue
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 112

            visible: downloadModel.logText.length > 0
            radius: 4
            color: ui.theme.buttonColor
            border.color: ui.theme.strokeColor

            Flickable {
                id: logFlick

                anchors.fill: parent
                anchors.margins: 8

                contentHeight: logArea.implicitHeight
                clip: true

                TextEdit {
                    id: logArea

                    width: logFlick.width

                    text: downloadModel.logText
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap

                    color: ui.theme.fontPrimaryColor
                    font: ui.theme.bodyFont
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            StyledBusyIndicator {
                visible: downloadModel.running
                running: downloadModel.running
                indicatorSize: 18
            }

            StyledTextLabel {
                id: statusLabel

                Layout.fillWidth: true

                text: downloadModel.statusText
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.WordWrap
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Item {
                Layout.fillWidth: true
            }

            FlatButton {
                text: qsTrc("appshell/download", "Cancel")

                onClicked: {
                    downloadModel.cancel()
                    root.reject()
                }
            }

            FlatButton {
                text: qsTrc("appshell/download", "Download")
                accentButton: true
                enabled: !downloadModel.running && urlField.hasText

                onClicked: {
                    root.startDownload()
                }
            }
        }
    }
}
