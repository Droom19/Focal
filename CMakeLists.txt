cmake_minimum_required(VERSION 3.21)
project(Focal VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia Network)

set(SOURCES
    src/main.cpp
    src/Theme.h                   src/Theme.cpp

    src/models/Settings.h
    src/models/FocusSession.h
    src/models/Flashcard.h        src/models/Flashcard.cpp
    src/models/Habit.h
    src/models/DeepWorkSession.h
    src/models/PlannerTask.h      src/models/PlannerTask.cpp
    src/models/PomodoroTimer.h    src/models/PomodoroTimer.cpp
    src/models/Rewards.h          src/models/Rewards.cpp
    src/models/Profile.h
    src/models/SoundPlayer.h      src/models/SoundPlayer.cpp
    src/models/Calculator.h       src/models/Calculator.cpp
    src/models/CompanionPack.h    src/models/CompanionPack.cpp
    src/models/DiscordPresence.h  src/models/DiscordPresence.cpp

    src/net/SupabaseClient.h      src/net/SupabaseClient.cpp
    src/net/SyncService.h         src/net/SyncService.cpp

    src/data/DataStore.h          src/data/DataStore.cpp
    src/data/DemoData.h           src/data/DemoData.cpp

    src/ui/UiHelpers.h            src/ui/UiHelpers.cpp
    src/ui/SegmentedControl.h     src/ui/SegmentedControl.cpp
    src/ui/MainWindow.h           src/ui/MainWindow.cpp
    src/ui/TodayPage.h            src/ui/TodayPage.cpp
    src/ui/CandleWidget.h         src/ui/CandleWidget.cpp
    src/ui/ProgressRing.h         src/ui/ProgressRing.cpp
    src/ui/StudyPage.h            src/ui/StudyPage.cpp
    src/ui/PomodoroPage.h         src/ui/PomodoroPage.cpp
    src/ui/StreakPage.h           src/ui/StreakPage.cpp
    src/ui/HeatmapWidget.h        src/ui/HeatmapWidget.cpp
    src/ui/FlashcardsPage.h       src/ui/FlashcardsPage.cpp
    src/ui/FlipCard.h             src/ui/FlipCard.cpp
    src/ui/ImportDialog.h         src/ui/ImportDialog.cpp
    src/ui/HabitsPage.h           src/ui/HabitsPage.cpp
    src/ui/DeepWorkView.h         src/ui/DeepWorkView.cpp
    src/ui/PlannerPage.h          src/ui/PlannerPage.cpp
    src/ui/CalculatorPage.h       src/ui/CalculatorPage.cpp
    src/ui/CompanionStage.h       src/ui/CompanionStage.cpp
    src/ui/SocialPage.h           src/ui/SocialPage.cpp
    src/ui/MonthGrid.h            src/ui/MonthGrid.cpp
    src/ui/Dialogs.h              src/ui/Dialogs.cpp
    src/ui/RewardsPage.h          src/ui/RewardsPage.cpp
    src/ui/PetArt.h               src/ui/PetArt.cpp
    src/ui/RoamingPet.h           src/ui/RoamingPet.cpp
    src/ui/MediaImage.h           src/ui/MediaImage.cpp
    src/ui/BannerWidget.h         src/ui/BannerWidget.cpp
    src/ui/AvatarWidget.h         src/ui/AvatarWidget.cpp
    src/ui/ProfileCard.h          src/ui/ProfileCard.cpp
    src/ui/ProfileDialog.h        src/ui/ProfileDialog.cpp
)

# The Windows icon resource is compiled on its own target: windres cannot
# handle include paths containing spaces, and this target has none.
add_library(focal_icon OBJECT resources/focal.rc)
set_target_properties(focal_icon PROPERTIES AUTOMOC OFF AUTORCC OFF)

qt_add_executable(Focal WIN32
    ${SOURCES}
    resources/resources.qrc
    $<TARGET_OBJECTS:focal_icon>
)

target_include_directories(Focal PRIVATE src)
target_compile_definitions(Focal PRIVATE FOCAL_VERSION="${PROJECT_VERSION}")
target_link_libraries(Focal PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network crypt32)

# ---- Developer tools (never packaged) ----------------------------------------
# spritecut: cleans and normalizes companion sprite sheets (see tools/spritecut).
qt_add_executable(spritecut tools/spritecut/main.cpp)
target_link_libraries(spritecut PRIVATE Qt6::Gui)
set_target_properties(spritecut PROPERTIES EXCLUDE_FROM_ALL ON)
# iconexport: saves the app icon as a PNG (Discord application, store pages).
qt_add_executable(iconexport tools/iconexport/main.cpp src/Theme.cpp src/ui/UiHelpers.cpp)
target_include_directories(iconexport PRIVATE src)
target_link_libraries(iconexport PRIVATE Qt6::Widgets)
set_target_properties(iconexport PROPERTIES EXCLUDE_FROM_ALL ON)

# ---- Tests (ctest)---------------------------------------------------------
option(FOCAL_BUILD_TESTS "Build the Focal unit tests" ON)
if(FOCAL_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    # One executable per test file; each links only the non-UI code it needs.
    set(FOCAL_CORE_SOURCES
        src/Theme.cpp
        src/data/DataStore.cpp
        src/models/Flashcard.cpp
        src/models/PlannerTask.cpp
        src/models/Rewards.cpp
        src/models/CompanionPack.cpp
    )
    function(focal_test name)
        qt_add_executable(${name} tests/${name}.cpp ${ARGN})
        target_include_directories(${name} PRIVATE src)
        target_link_libraries(${name} PRIVATE Qt6::Widgets Qt6::Test)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()
    focal_test(tst_focus ${FOCAL_CORE_SOURCES})
    focal_test(tst_tasks ${FOCAL_CORE_SOURCES})
    focal_test(tst_calculator src/models/Calculator.cpp)
    focal_test(tst_companion ${FOCAL_CORE_SOURCES})
    focal_test(tst_discord ${FOCAL_CORE_SOURCES} src/models/DiscordPresence.cpp src/models/PomodoroTimer.cpp
               src/models/SoundPlayer.cpp)
    target_link_libraries(tst_discord PRIVATE Qt6::Multimedia Qt6::Network)
endif()
