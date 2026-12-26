#include "people/item.h"
#include "rules/rules.h"

using namespace godot;

namespace {

Dictionary get_level_rules(const Item &item) {
	const Array levels = item.get_kind_rules().get("levels", Array());
	const Variant rules = item.level > 0 && item.level <= levels.size() ? levels[item.level - 1] : Variant();
	return rules.get_type() == Variant::DICTIONARY ? (Dictionary)rules : Dictionary();
}

} // namespace

Dictionary Item::get_kind_rules() const {
	return Rules::get("items").get(kind, Dictionary());
}

bool Item::exists() const {
	return !get_level_rules(*this).is_empty();
}

String Item::get_name() const {
	return get_level_rules(*this).get("name", get_kind_rules().get("name", ""));
}

Dictionary Item::get_cost() const {
	return get_level_rules(*this).get("cost", Dictionary());
}

Dictionary Item::get_needs() const {
	return get_level_rules(*this).get("needs", Dictionary());
}

double Item::get_use(const Dictionary &uses) const {
	return is_empty() ? 0 : (double)uses.get(kind, 0) * (double)Array(Rules::get("item_rules")["pace"])[level - 1];
}

double Item::get_by_level(const char *list) const {
	const Array values = get_kind_rules().get(list, Array());
	return is_empty() || values.is_empty() ? 0 : (double)values[level - 1];
}

Item Item::load(const Array &saved) {
	const Item item = saved.size() == 2 ? Item{ saved[0], saved[1] } : Item();
	return item.exists() ? item : Item();
}
