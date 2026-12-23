# SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Views. Only uses types registered by OpenLumiere.Vm (and the neutral
# VideoSurface). No business logic.
qt_add_library(ol_ui_qml STATIC)

set_source_files_properties(Theme.qml Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(ol_ui_qml
    URI OpenLumiere.Ui
    VERSION 1.0
    QML_FILES
        Main.qml
        Theme.qml
        Icons.qml
        Format.js
        SvgIcon.qml
        IconButton.qml
        PillButton.qml
        SeekBar.qml
        VolumeSlider.qml
        ControlBar.qml
        SidePanel.qml
        StyledMenu.qml
        ActionMenuItem.qml
        MenuLine.qml
        PlayerMenu.qml
        SettingsDialog.qml
        FitText.qml
        TouchGestures.qml
        KeymapPage.qml
        SubtitlePreview.qml
        KeyboardLayouts.js
        TitleBar.qml
        UpdatePrompt.qml
        ExperimentalInstall.qml
        ColorPicker.qml
        ResizeEdges.qml
    IMPORTS OpenLumiere.Vm OpenLumiere.Video
)

target_link_libraries(ol_ui_qml PRIVATE Qt6::Quick)
