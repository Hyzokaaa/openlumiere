# SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Domain logic. QtCore (+ QtSql) only: no QtGui/QtQuick, no mpv.
qt_add_library(ol_core STATIC
    result.h
    media.h media.cpp
    player_state.h player_state.cpp
    i_player_backend.h
    action_registry.h action_registry.cpp
    keymap.h keymap.cpp
    keymap_service.h keymap_service.cpp
    key_commands.h key_commands.cpp
    frame_capture.h frame_capture.cpp
    osd.h
    playback_actions.h playback_actions.cpp
    settings_schema.h settings_schema.cpp
    settings_store.h settings_store.cpp
    settings_file.h settings_file.cpp
    languages.h languages.cpp
    player_preferences.h player_preferences.cpp
    media_identifier.h media_identifier.cpp
    history_store.h history_store.cpp
    resume_service.h resume_service.cpp
    last_session.h last_session.cpp
    folder_playlist.h folder_playlist.cpp
    i_power_inhibitor.h
    sleep_guard.h sleep_guard.cpp
    app_version.h app_version.cpp
    i_release_feed.h release_feed.cpp
    i_taskbar_recent.h
    i_update_installer.h
    recent_files.h recent_files.cpp
    launch_request.h launch_request.cpp
    update_checker.h update_checker.cpp
    i_subtitle_engine.h
    subtitle_service.h subtitle_service.cpp
    subtitle_style.h subtitle_style.cpp
    subtitle_providers.h subtitle_providers.cpp
    i_thumbnailer.h
    thumbnail_service.h thumbnail_service.cpp
    picture_settings.h
    picture_controls.h picture_controls.cpp
)

target_include_directories(ol_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ol_core PUBLIC Qt6::Core Qt6::Sql)
