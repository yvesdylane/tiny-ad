#pragma once

#include "town/town.h"

/// Short texts about what is possible, for the hints of buttons.
namespace advice {

using namespace godot;

/// What the town must have before it can build this. Empty when it can.
String find_building_lock(const Town *town, const String &kind, int level = 1);
/// The highest level that a new building can begin at, but not more than wanted.
int get_level(const Town *town, const String &kind, int wanted);
/// All that can be built, now or later, in the order of the rules.
std::vector<String> get_buildings(const Town *town);

/// Why a task is not possible yet.
String find_task_lock(const Town *town, const String &task);
/// How an activity suits these people. bad is set when it is a warning.
String describe_fit(const Town *town, const std::vector<Person *> &people, const String &task, bool &bad);

/// What an item does for its owner, in a line.
String describe_item(const Town *town, const Item &item, const Person *person = nullptr);
/// "Needs 30 strength and 15 defence"
String describe_needs(const Item &item);

/// "miners", "footmen"
String get_plural(const String &title);

} // namespace advice
