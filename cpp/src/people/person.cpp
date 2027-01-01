#include "people/person.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_activity(const String &activity) {
	return Rules::get("activities").get(activity, Dictionary());
}

/// Adds up one effect over the personal traits, which are written as "calm, brave".
double get_trait_bonus(const String &traits, const char *effect, int stat = -1) {
	const Dictionary all = Rules::get("traits");
	double sum = 0;
	for (const String &name : traits.split(", ")) {
		const Dictionary rules = all.get(name, Dictionary());
		if (stat < 0 || (int)rules.get("stat", -1) == stat) {
			sum += (double)rules.get(effect, 0);
		}
	}
	return sum;
}

/// The trait of the class and the personal ones together, which have a limit.
double limit_gain(double gain) {
	return MIN(gain, (double)Rules::data()["most_bonus"]);
}

} // namespace

int Person::get_skill_level(const String &skill) const {
	return Array(skills.get(skill, Array::make(0, 0)))[0];
}

double Person::get_skill_percent(const String &skill) const {
	return Array(skills.get(skill, Array::make(0, 0)))[1];
}

double Person::get_skill_speed(const String &skill, const String &activity) const {
	const Dictionary rules = Rules::get("growing");
	const int now = get_skill_level(skill);
	if (now >= (int)rules["most_skill_level"]) {
		return 0;
	}
	const bool training = get_activity(activity).get("training", false);
	return 100 / ((double)rules["skill_days"] * (now + 1)) * limit_gain(get_class().get_gain(activity) * (1 + get_trait_bonus(traits, "skills"))) * (training ? 1 + get_bonus("training") : 1);
}

bool Person::is_at_highest_level() const {
	return level > Array(Rules::get("growing")["experience"]).size();
}

double Person::get_level_percent() const {
	return is_at_highest_level() ? 100 : 100 * experience / (double)Array(Rules::get("growing")["experience"])[level - 1];
}

double Person::get_stat_speed(int stat, const String &activity) const {
	const Dictionary rules = Rules::get("growing"), work = get_activity(activity);
	const PersonClass mine = get_class();
	const bool final = is_at_highest_level();
	if (mine.get_fit(activity) == PersonClass::OPPOSITE && mine.get_lowered_stat() == stat) {
		return final || stats[stat] <= class_stats[stat] ? 0 : -(double)Rules::data()["opposite_loss_in_100_days"] / 100;
	}
	if (work.is_empty() || (final && extra_points >= (int)rules["extra_points"])) {
		return 0;
	}
	const String size = Array(work["grows"])[stat];
	const double full_speed_until = Array(rules["full_speed_until"])[stat];
	const double points = (double)Dictionary(rules["percent_in_100_days"]).get(size, 0) / 100 * full_speed_until;
	const double slowing = MIN(1.0, full_speed_until / MAX(stats[stat], 1));
	return points / 100 * (double)work["speed"] * slowing * limit_gain(mine.get_gain(activity) * (1 + get_trait_bonus(traits, "growth", stat)));
}

double Person::get_bonus(const char *effect) const {
	double sum = get_trait_bonus(traits, effect);
	const Array names = learnt.keys();
	for (int i = 0; i < names.size(); i++) {
		const Array lessons = PersonClass::find(learnt[names[i]]).get_lessons();
		for (int k = 0; k < lessons.size(); k++) {
			const Dictionary lesson = lessons[k];
			if (lesson["name"] == names[i] && lesson.has("does")) {
				sum += (double)Dictionary(lesson["does"]).get(effect, 0);
			}
		}
	}
	return sum;
}

double Person::get_weapon_factor(const Item &item) const {
	const String skill = item.get_kind_rules().get("skill", "");
	const Dictionary rules = Rules::get("item_rules");
	return skill.is_empty() ? 1.0 : (double)rules["unskilled"] + (double)rules["per_weapon_skill"] * get_skill_level(skill);
}

double Person::get_use(const Dictionary &uses) const {
	return held.is_empty() ? 0.0 : held.get_use(uses) * get_weapon_factor(held);
}

double Person::get_stat(int stat) const {
	double value = stats[stat];
	if (stat == DEFENCE && !held.is_empty()) {
		const Array block = get_weapon().get("block", Array());
		value *= 1 + (block.is_empty() ? 0.0 : (double)block[CLAMP(held.level, 1, (int)block.size()) - 1]);
	}
	return value * MAX(1 + get_added(stat), 0.1);
}

/// A shield doesn't help against who stands behind them.
double Person::get_open_defence() const {
	return stats[DEFENCE] * MAX(1 + get_added(DEFENCE), 0.1);
}

Dictionary Person::get_weapon() const {
	const Dictionary all = Rules::get("fighting")["weapons"];
	return all.get(held.kind, all["hands"]);
}

double Person::get_damage(const Dictionary &weapon, const Item &item) const {
	const Dictionary rules = Rules::get("item_rules");
	double damage = weapon.get("damage", 0);
	if (const double held_damage = item.get_damage(); held_damage > 0) {
		damage = held_damage * (double)weapon.get("share", 1) * ((double)rules["unskilled"] + (double)rules["per_weapon_skill"] * get_skill_level(weapon["skill"]));
	}
	return damage * get_stat(STRENGTH) / (double)rules["damage_strength"] * (1 + get_bonus("hits"));
}

double Person::get_reach(const Dictionary &weapon, const Item &item) const {
	if (!weapon.has("shoots")) {
		return weapon["reach"];
	}
	const double bow = item.get_reach() > 0 ? item.get_reach() : (double)weapon["reach"];
	return bow * (1 + get_bonus("range") + (double)Rules::get("item_rules")["reach_per_skill"] * get_skill_level(weapon["skill"]));
}

bool Person::is_soldier() const {
	return get_class().is_soldier();
}

bool Person::is_brave() const {
	return is_soldier() || (bool)get_weapon().get("brave", false);
}

String Person::find_missing_for(const Item &item) const {
	const Dictionary needs = item.get_needs();
	const Array all = Rules::data()["stats"];
	PackedStringArray missing;
	for (int i = 0; i < 4; i++) {
		const String name = String(Array(all[i])[1]).to_lower();
		if (stats[i] < (int)needs.get(name, 0)) {
			missing.push_back(vformat("%d %s", needs[name], name));
		}
	}
	return missing.is_empty() ? String() : "Needs " + String(" and ").join(missing);
}

bool Person::practise(const String &activity, const String &skill, double days, double boost, double experience_share, const Ref<RandomNumberGenerator> &random, String &news) {
	bool changed = false;
	past[activity] = (double)past.get(activity, 0) + days;

	if (const double speed = get_skill_speed(skill, activity) * boost; speed > 0) {
		const double percent = get_skill_percent(skill) + speed * days;
		const int now = get_skill_level(skill);
		skills[skill] = percent >= 100 ? Array::make(now + 1, 0) : Array::make(now, percent);
		changed = percent >= 100;
	}
	for (int i = 0; i < 4; i++) { // by chance, so two people who do the same still become different
		const double speed = get_stat_speed(i, activity);
		if (speed != 0 && random->randf() < Math::abs(speed) * days) {
			stats[i] += speed > 0 ? 1 : -1;
			extra_points += speed > 0 && is_at_highest_level();
		}
	}
	if (gain_experience((double)Rules::get("growing")["experience_per_day"] * experience_share * get_class().get_gain(activity) * days)) {
		news = "Someone is now level " + itos(level);
		changed = true;
	}
	return learn_lessons(random, news) || changed;
}

bool Person::gain_experience(double amount) {
	const Array needed = Rules::get("growing")["experience"];
	const int before = level;
	experience += amount;
	while (!is_at_highest_level() && experience >= (double)needed[level - 1]) {
		experience -= (double)needed[level - 1];
		level++;
	}
	if (is_at_highest_level()) {
		experience = 0;
	}
	return level > before;
}

std::vector<PersonClass> Person::get_next_classes() const {
	std::vector<std::pair<double, PersonClass>> found;
	for (const PersonClass &next : PersonClass::get_after(title)) {
		const Dictionary needs = next.get_needs();
		const Array names = needs.keys();
		double done = 0, best = 0;
		for (int i = 0; i < names.size(); i++) {
			const double value = get_skill_level(names[i]) + get_skill_percent(names[i]) / 100;
			done += MIN(value / (double)needs[names[i]], 1.0) / names.size();
			best = MAX(best, value);
		}
		if (best > 0 || next.get_tier() > 1) {
			found.push_back({ done * 1000 + best, next });
		}
	}
	std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
	std::vector<PersonClass> list;
	for (const auto &entry : found) {
		list.push_back(entry.second);
	}
	return list;
}

bool Person::has_skills_for(const PersonClass &next) const {
	const Dictionary needs = next.get_needs();
	const Array names = needs.keys();
	for (int i = 0; i < names.size(); i++) {
		if (get_skill_level(names[i]) < (int)needs[names[i]]) {
			return false;
		}
	}
	return true;
}

void Person::take_class(const PersonClass &next, const Ref<RandomNumberGenerator> &random, String &news) {
	title = next.name;
	std::copy(stats, stats + 4, class_stats);
	learn_lessons(random, news);
}

std::vector<double> Person::get_lesson_chances() const {
	const Dictionary rules = Rules::get("learning_chances"), activities = Rules::get("activities");
	const Array lessons = get_class().get_lessons(), done = past.keys();
	double all_days = 0;
	for (int i = 0; i < done.size(); i++) {
		all_days += (double)past[done[i]];
	}
	std::vector<double> chances;
	double sum = 0;
	for (int i = 0; i < lessons.size(); i++) {
		const Dictionary lesson = lessons[i];
		const String after = lesson.get("after", ""), a_little_after = lesson.get("a_little_after", "");
		double chance = learnt.has(lesson["name"]) ? 0 : (double)rules["other"];
		for (int k = 0; k < done.size() && chance > 0; k++) { // each part of their past counts by its days
			const String activity = done[k];
			const bool fits = after == activity || (after == "any" && (bool)Dictionary(activities.get(activity, Dictionary())).get("training", false));
			const double weight = fits ? rules["fits"] : a_little_after == activity ? rules["partly"] : rules["other"];
			chance += (weight - (double)rules["other"]) * (double)past[activity] / MAX(all_days, 0.001);
		}
		chances.push_back(chance);
		sum += chance;
	}
	for (double &chance : chances) {
		chance = sum > 0 ? chance / sum : 0;
	}
	return chances;
}

/// At certain levels of its main skill, a class learns one of its skills. What someone did
/// before makes some of them likelier.
bool Person::learn_lessons(const Ref<RandomNumberGenerator> &random, String &news) {
	const PersonClass mine = get_class();
	const Array levels = mine.get_lesson_levels(), lessons = mine.get_lessons();
	const int now = get_skill_level(mine.get_main_skill());
	int due = 0;
	for (int i = 0; i < levels.size(); i++) {
		due += now >= (int)levels[i];
	}
	bool result = false;
	while (learnt.values().count(title) < due) {
		const std::vector<double> chances = get_lesson_chances();
		double left = random->randf();
		int chosen = -1;
		for (size_t i = 0; i < chances.size() && left >= 0; i++) {
			if (chances[i] > 0) {
				chosen = i;
				left -= chances[i];
			}
		}
		if (chosen < 0) {
			break; // knows them all
		}
		const String name = Dictionary(lessons[chosen])["name"];
		learnt[name] = title;
		news = vformat("%s has learnt: %s", title, name);
		result = true;
	}
	return result;
}

void Person::spread_points(int points, const Ref<RandomNumberGenerator> &random) {
	const Dictionary rules = Rules::data();
	std::fill(stats, stats + 4, (int)rules["least_stat"]);
	stats[0] = get_class().get_least_health();
	int left = points - stats[0] - stats[1] - stats[2] - stats[3];
	while (left > 0) { // a few at a time, or everyone would be nearly the same
		const int some = MIN(random->randi_range(1, rules["most_at_once"]), left);
		stats[random->randi() % 4] += some;
		left -= some;
	}
	std::copy(stats, stats + 4, class_stats);
}

void Person::enlarge_old_stats() {
	const Array times = Rules::get("growing")["old_story_times"];
	for (int i = 0; i < 4; i++) {
		stats[i] *= (int)times[i];
		class_stats[i] *= (int)times[i];
	}
	const int least = get_class().get_least_health();
	stats[0] = MAX(stats[0], least);
	class_stats[0] = MAX(class_stats[0], least);
}

void Person::guess_level() {
	const Dictionary rules = Rules::get("growing");
	const double days = rules["skill_days"];
	const Array names = skills.keys();
	double worked = 0;
	for (int i = 0; i < names.size(); i++) {
		const int now = get_skill_level(names[i]);
		worked += days * (now * (now + 1) / 2 + (now + 1) * get_skill_percent(names[i]) / 100);
	}
	gain_experience(worked * (double)rules["experience_per_day"]);
}

String Person::begin_sentence(const String &text) {
	return text.left(1).to_upper() + text.substr(1);
}

String Person::with_article(const String &name) {
	return (String("AEIOU").contains(name.left(1).to_upper()) ? "an " : "a ") + name.to_lower();
}
