#pragma once

class DataStore;

// Realistic sample content so the app looks alive on first launch:
// a C++ flashcard deck, habits, deep-work sessions, planner tasks and
// about three weeks of focus history for the streak and heatmap.
namespace DemoData {
void fill(DataStore& store);   // replaces all lists, keeps settings
}
