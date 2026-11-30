# SPDX-FileCopyrightText: 2026 Maik-0000FF
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(Qt6 REQUIRED COMPONENTS Test)

# The source tree. Named once here and read everywhere below, whatever a target
# wants it for. Every spelling of it would be another thing to keep right on
# the day the directory moves.
set(BINDPEEK_SRC_DIR "${CMAKE_SOURCE_DIR}/src")

add_executable(test_sources test_sources.cpp)
# Qt6::Network for the fake compositor the Hyprland backend is asked through.
target_link_libraries(test_sources PRIVATE bindpeek_sources Qt6::Network
                                           Qt6::Test)

# The sample files live in the source tree; the path is handed to the test so
# that it runs from any build directory.
target_compile_definitions(test_sources
  PRIVATE BINDPEEK_SAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/samples"
)

add_test(NAME sources COMMAND test_sources)

# The saved shortcut overrides of KDE applications. Pure Qt Core: the files are
# written into a temporary data home by the test itself.
add_executable(test_kxmlgui test_kxmlgui.cpp)
target_link_libraries(test_kxmlgui PRIVATE bindpeek_sources Qt6::Test)

add_test(NAME kxmlgui COMMAND test_kxmlgui)

# Reads the QML and the controller header as text, so it needs neither a
# window nor a running session.
add_executable(test_qml_contract test_qml_contract.cpp)
target_link_libraries(test_qml_contract PRIVATE bindpeek_sources Qt6::Test)
target_compile_definitions(test_qml_contract
  PRIVATE BINDPEEK_SRC="${BINDPEEK_SRC_DIR}"
)

add_test(NAME qml_contract COMMAND test_qml_contract)

add_executable(test_settings test_settings.cpp)
target_link_libraries(test_settings PRIVATE bindpeek_sources Qt6::Test)

add_test(NAME settings COMMAND test_settings)

add_executable(test_compositor test_compositor.cpp)
target_link_libraries(test_compositor PRIVATE bindpeek_sources Qt6::Network
                                            Qt6::Test)

add_test(NAME compositor COMMAND test_compositor)

# The controller is the second consumer of groupBinds and lives in the
# executable, where no other test target reaches it. Its source is compiled in
# here together with the client it holds a pointer to; no connection is made,
# the client is only constructed and used to deliver a signal.
add_executable(test_overlay
  test_overlay.cpp
  ${BINDPEEK_SRC_DIR}/OverlayController.cpp
  ${BINDPEEK_SRC_DIR}/WatchClient.cpp
)
target_link_libraries(test_overlay PRIVATE bindpeek_sources
                                           bindpeek_watch_protocol Qt6::Test)
# The client names the program it belongs to in the one line it writes, and
# takes that name from the build the way the programs do. A target that
# compiles it in has to say which name that is, and reads it off the panel
# rather than writing it out: the name lives with the target it belongs to.
target_compile_definitions(test_overlay
  PRIVATE BINDPEEK_PROGRAM_NAME="$<TARGET_FILE_BASE_NAME:bindpeek>"
)

add_test(NAME overlay COMMAND test_overlay)

# The text output is written by main.cpp, which nothing links against, so the
# program itself is run. Not a duplicate of the grouping unit tests: those
# cover the function, this covers that the output actually goes through it.
# The duplicate heading lived here and only here, and this sample is the shape
# that produced it, a submap interrupting the entries around it.
#
# The assertion counts repetitions instead of looking for a particular word, so
# it holds in every language. Pinning the language was tried and does not work:
# Qt picks its catalogue through QLocale::uiLanguages(), which weighs LANGUAGE
# above LC_ALL, and a German session would then fail this test for no reason
# that has anything to do with the code.
#
# Headings are the lines that carry no indent, minus the summary on the first
# line. At least two are expected, or a run that printed nothing would pass.
#
# Two things about the shell it runs in. bash rather than sh, and pipefail with
# it, because the status of a pipeline is otherwise the status of its last
# command alone: a program that dies half way through hands what it managed to
# print to the awk, which is satisfied by it and reports success. Under a
# sanitizer that is precisely the run that has to fail. Not sh, because the
# shell that name points at on several distributions has no pipefail.
#
# And nothing is silenced. The program writes its notes to the error stream,
# which the awk never reads, so quieting it buys nothing and costs the one
# thing that matters when something goes wrong: the report is written to
# exactly that stream, and a run that throws it away fails with nothing to say
# why.
add_test(NAME list_groups_once COMMAND bash -c
  "set -o pipefail; $<TARGET_FILE:bindpeek> --list --environment hyprland --source '${CMAKE_CURRENT_SOURCE_DIR}/samples/hyprland-binds.json' | awk 'NR > 1 && NF && $0 !~ /^  / { seen[$0]++; n++ } END { if (n < 2) exit 1; for (h in seen) if (seen[h] != 1) exit 1 }'")

# The bound the panel is measured against lives in Appearance, which no other
# test target reaches: it is compiled into both executables rather than into
# the shared library, because it needs the GUI classes the library does not
# link. Its sources are compiled in here for that reason, and the scheme reader
# it holds a pointer to comes along; nothing here creates either object, the
# rule under test takes plain sizes.
add_executable(test_appearance
  test_appearance.cpp
  ${BINDPEEK_SRC_DIR}/Appearance.cpp
  ${BINDPEEK_SRC_DIR}/SystemScheme.cpp
)
target_link_libraries(test_appearance PRIVATE bindpeek_sources Qt6::Gui
                                              Qt6::DBus Qt6::Test)

add_test(NAME appearance COMMAND test_appearance)

# The rule that waits for a tray lives with the editor, which no other test
# target reaches, so its source is compiled in here. It needs neither a tray
# nor a bus nor a window: the question it asks is handed to it, which is why it
# was pulled out of main.cpp in the first place.
add_executable(test_tray_wait
  test_tray_wait.cpp
  ${BINDPEEK_SRC_DIR}/editor/TrayWait.cpp
)
target_include_directories(test_tray_wait
  PRIVATE ${BINDPEEK_SRC_DIR}/editor
)
target_link_libraries(test_tray_wait PRIVATE Qt6::Test)

add_test(NAME tray_wait COMMAND test_tray_wait)

# The panel itself, instantiated and measured. Appearance and the scheme reader
# it holds are compiled in for the same reason as above: they are not in the
# shared library. Quick comes along because this one needs a window, which is
# why it is also the only test told to use the offscreen platform: it must run
# where there is no display, and asking for one would fail the whole suite.
add_executable(test_panel_layout
  test_panel_layout.cpp
  ${BINDPEEK_SRC_DIR}/Appearance.cpp
  ${BINDPEEK_SRC_DIR}/SystemScheme.cpp
)
target_link_libraries(test_panel_layout PRIVATE bindpeek_sources Qt6::Gui
                                                Qt6::DBus Qt6::Qml Qt6::Quick
                                                Qt6::Test)
# The QML is read from the source tree, so the test runs from any build
# directory.
target_compile_definitions(test_panel_layout
  PRIVATE BINDPEEK_SRC="${BINDPEEK_SRC_DIR}"
)

add_test(NAME panel_layout COMMAND test_panel_layout)
# A ceiling of its own, because this one waits rather than computes.
#
# Its cases hand a fitting a minute to come to rest before calling it stuck,
# and several of them do it in turn, so a run where nothing rests sits there
# for minutes. A run that passes takes about eight seconds here, and a small
# multiple of that under a sanitizer. Ten minutes leaves every passing run
# alone and ends the stuck one.
#
# Deliberately no sum over the individual waits. A failed check returns from
# the case it is in, so the waits written after it are never reached, and a
# total worked out from the waits alone comes out far above what a stuck run
# actually costs. The value below does not rest on such a total, and neither
# does the next wait somebody adds.
#
# The other bound is the lane. The narrowest one this runs in has thirty
# minutes for the packages, the build and the whole suite together, so a
# ceiling up near that is one the lane reaches first, and a run that ends with
# its lane ends for a reason that says nothing about any fitting.
set_tests_properties(panel_layout PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
  TIMEOUT 600
)

# Where the panel is put. The rule lives in the executable, where no other test
# target reaches it, so its source is compiled in here. It needs the layer-shell
# headers for the anchor flags it hands back, but neither a surface nor a
# compositor: making one is what needs those, and deciding where it goes does
# not.
#
# Appearance comes along, and the scheme reader it holds a pointer to with it,
# for the one case that holds the reserve against the margins: the two state
# the same rule and are kept in different files, so one test has to see both.
# Nothing here creates either object; the rule under test takes plain values.
add_executable(test_layer_placement
  test_layer_placement.cpp
  ${BINDPEEK_SRC_DIR}/LayerPlacement.cpp
  ${BINDPEEK_SRC_DIR}/Appearance.cpp
  ${BINDPEEK_SRC_DIR}/SystemScheme.cpp
)
target_link_libraries(test_layer_placement PRIVATE bindpeek_sources
                                                   LayerShellQt::Interface
                                                   Qt6::Gui Qt6::DBus
                                                   Qt6::Test)

add_test(NAME layer_placement COMMAND test_layer_placement)

# The state the keyboard watch keeps, measured without a keyboard. That is what
# the service is split for: the part with a state takes key codes and hands
# back a record, and the part that opens descriptors keeps no state of its own.
# The client is compiled in so that both ends of the record are measured in
# one place: the service writes it and the panel reads it, and the reading is
# the only checking code on the panel side of the socket.
#
# The socket side is compiled in as well, and with it the door it asks at: who
# holds the other end of a connection and which seat they are sitting at. That
# is the part where a mistake is not a panel that fails to appear but one
# person hearing another's keyboard, so it is measured over a real socket, with
# the two questions answered by the case instead of by logind.
add_executable(test_watch
  test_watch.cpp
  ${BINDPEEK_SRC_DIR}/WatchClient.cpp
  ${BINDPEEK_SRC_DIR}/watch/Server.cpp
)
# Libsystemd for the socket side: it asks the service manager for the listening
# socket and logind for the seats. The cases here hand in their own answers to
# the second, and the first is asked only on the path they do not take.
target_link_libraries(test_watch PRIVATE bindpeek_watch_core bindpeek_sources
                                         PkgConfig::Libsystemd Qt6::Test)
# The client is compiled in here as well, and names the panel for the same
# reason as above.
target_compile_definitions(test_watch
  PRIVATE BINDPEEK_PROGRAM_NAME="$<TARGET_FILE_BASE_NAME:bindpeek>"
)

add_test(NAME watch COMMAND test_watch)

# The command line the two Qt programs share. Its source is compiled in here
# because it lives in the executables rather than in the shared library: it
# reads the name of the binary from the build, and this target is a binary of
# its own, so it is given a name the same way the programs are.
add_executable(test_command_line
  test_command_line.cpp
  ${BINDPEEK_SRC_DIR}/CommandLine.cpp
)
target_include_directories(test_command_line PRIVATE ${BINDPEEK_SRC_DIR})
target_link_libraries(test_command_line PRIVATE Qt6::Test)
target_compile_definitions(test_command_line
  PRIVATE BINDPEEK_PROGRAM_NAME="$<TARGET_FILE_BASE_NAME:test_command_line>"
)

add_test(NAME command_line COMMAND test_command_line)

# Which app has focus. The class lives in the panel executable, so its source
# is compiled in; no bus is touched, the slot is called directly. The KWin
# script is read from the source tree to check it names the same object.
add_executable(test_active_app
  test_active_app.cpp
  ${BINDPEEK_SRC_DIR}/ActiveApp.cpp
)
target_include_directories(test_active_app PRIVATE ${BINDPEEK_SRC_DIR})
target_link_libraries(test_active_app PRIVATE Qt6::DBus Qt6::Test)
target_compile_definitions(test_active_app
  PRIVATE BINDPEEK_SRC="${BINDPEEK_SRC_DIR}"
)

add_test(NAME active_app COMMAND test_active_app)

# The pure half of the in-app reader. Built only with the KDE backend, which it
# shares its key conversion with.
if(BINDPEEK_WITH_KDE)
  add_executable(test_kde_app test_kde_app.cpp)
  target_link_libraries(test_kde_app PRIVATE bindpeek_sources Qt6::Test)
  add_test(NAME kde_app COMMAND test_kde_app)
endif()

# What each key of the keyboard panel shows for the modifiers held.
add_executable(test_keyboard_keys test_keyboard_keys.cpp)
target_link_libraries(test_keyboard_keys PRIVATE bindpeek_sources Qt6::Test)
add_test(NAME keyboard_keys COMMAND test_keyboard_keys)

# Documented default packs and micro's bindings.json laid over them.
add_executable(test_shortcut_pack test_shortcut_pack.cpp)
target_link_libraries(test_shortcut_pack PRIVATE bindpeek_sources Qt6::Test)
add_test(NAME shortcut_pack COMMAND test_shortcut_pack)
