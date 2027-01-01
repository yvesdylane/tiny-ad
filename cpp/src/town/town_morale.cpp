// How people feel: what they are made proud of, and what they mourn.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

bool Town::is_in_revolt() const {
	return morale < (int)Rules::get("morale")["revolt_under"];
}

int Town::get_morale_part(const String &part) const {
	const Dictionary rules = Rules::get("morale");
	if (part == "food") {
		return Math::round(food_part);
	}
	if (part == "losses") {
		double all = losses;
		for (const Grief &grief : griefs) {
			all -= grief.points;
		}
		return Math::round(all);
	}
	if (part == "religion") {
		return Math::round(religion * (double)rules["religion_share"]);
	}
	if (part == "administrator") {
		int levels = 0;
		for (const std::unique_ptr<Person> &person : people) {
			levels += person->title == "Administrator" ? person->get_skill_level("knowledge") : 0;
		}
		return MIN(levels * (int)rules["administrator_per_level"], (int)rules["administrator_most"]);
	}
	if (part == "decorations") {
		Dictionary standing;
		for (const std::unique_ptr<Place> &place : places) {
			if (place->built && Rules::get_building(place->node->get_kind()).has("morale")) {
				standing[place->node->get_kind()] = (int)standing.get(place->node->get_kind(), 0) + 1;
			}
		}
		const Array kinds = standing.keys();
		int points = 0;
		for (int i = 0; i < kinds.size(); i++) { // so many points for so many of them
			const Array gives = Rules::get_building(kinds[i])["morale"];
			points += (int)standing[kinds[i]] / (int)gives[1] * (int)gives[0];
		}
		return MIN(points, (int)rules["decorations_most"]);
	}
	if (part == "defences") {
		return Math::round(defended);
	}
	if (part == "army" || part == "economy") {
		const Dictionary power = rules["power"];
		return MIN((int)(measure_power(part == "army") / (double)power[part == "army" ? "army_per_point" : "economy_per_point"]), (int)power["most"]);
	}
	return Math::round((double)Dictionary(start["morale_parts"]).get(part, 0) + (part == "battles" ? fame : 0.0));
}

void Town::update_morale() {
	int total = Rules::get("morale")["start"];
	for (const char *part : { "food", "battles", "defences", "army", "economy", "losses", "administrator", "religion", "decorations" }) {
		total += get_morale_part(part);
	}
	morale = CLAMP(total, 0, 100);
}

/// Only what lasts counts, not the stock: it would hurt to spend it.
double Town::measure_power(bool army) const {
	const Dictionary rules = Dictionary(Rules::get("morale")["power"]);
	const Array army_buildings = rules["army_buildings"];
	double points = 0;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->is_soldier() != army || person->title == "Citizen") {
			continue;
		}
		points += 1 + person->level * (double)rules["per_personal_level"];
		if (army) {
			points += (person->held.level + person->armour.level) * (double)rules["per_item_level"];
		}
	}
	for (const std::unique_ptr<Place> &place : places) {
		const String kind = place->node->get_kind();
		if (place->built && !place->node->is_line() && !Rules::get_building(kind).has("small") && army_buildings.has(kind) == army) {
			points += place->node->get_level();
		}
	}
	const Array names = fields.keys();
	for (int i = 0; i < names.size(); i++) {
		if ((names[i] == Variant("military")) == army) {
			points += (get_field_level(names[i]) - 1) * (double)rules["per_field_level"];
		}
	}
	return points;
}

// Losses

/// Someone died, or a building was lost. People mourn for some days before it begins to hurt less.
void Town::grieve(double points) {
	griefs.push_back({ Rules::get("morale")["mourning_days"], points });
}

/// Something good against what is mourned, the newest first.
void Town::comfort(double points) {
	for (size_t i = griefs.size(); i > 0; i--) {
		const double less = MIN(griefs[i - 1].points, points);
		griefs[i - 1].points -= less;
		points -= less;
	}
	losses = MIN(losses + points, 0.0);
	update_morale();
}

void Town::mourn(double days) {
	losses = MIN(losses + (double)Rules::get("morale")["forgotten_per_day"] * days, 0.0);
	if (get_rival()) {
		losses *= Math::pow(1 - (double)Dictionary(Rules::get("morale")["enemy_town"])["forgotten"], days);
	}
	for (Grief &grief : griefs) {
		if ((grief.days -= days) <= 0) {
			losses -= grief.points;
		}
	}
	griefs.erase(std::remove_if(griefs.begin(), griefs.end(), [](const Grief &grief) { return grief.days <= 0; }), griefs.end());
}

// Defences

/// A group has set out for the town.
void Town::begin_invasion(const CreatureGroup *group) {
	Invasion invasion;
	for (const std::unique_ptr<Creature> &creature : creatures) {
		if (creature->group == group && creature->stage == Creature::RAIDING) {
			invasion.left.push_back(creature.get());
		}
	}
	invasion.size = invasion.left.size();
	if (invasion.size > 0) {
		invasions.push_back(invasion);
	}
}

Invasion *Town::find_invasion(const Creature *creature) {
	for (Invasion &invasion : invasions) {
		if (std::find(invasion.left.begin(), invasion.left.end(), creature) != invasion.left.end()) {
			return &invasion;
		}
	}
	return nullptr;
}

/// One of them is dead, and maybe the town did it.
void Town::lose_invader(const Creature *creature) {
	if (Invasion *invasion = find_invasion(creature)) {
		invasion->beaten += creature->slain ? 0 : 1;
		invasion->left.erase(std::find(invasion->left.begin(), invasion->left.end(), creature));
	}
}

/// It is over when nobody of them fights or carries off what they stole. The town defended itself when it killed them all, or
/// when they turned back without what they came for.
void Town::judge_invasions() {
	const Dictionary rules = Rules::get("morale");
	for (size_t i = invasions.size(); i > 0; i--) {
		const Invasion invasion = invasions[i - 1];
		if (std::any_of(invasion.left.begin(), invasion.left.end(), [](const Creature *one) { return one->is_alive() && (one->stage == Creature::RAIDING || one->stage == Creature::FIGHTING || one->loot_amount > 0); })) {
			continue;
		}
		invasions.erase(invasions.begin() + i - 1);
		const bool harmless = !invasion.robbed && !invasion.ruined && invasion.kills < invasion.size * (double)rules["defence_kills"];
		const bool all_dead = invasion.left.empty() && invasion.beaten > 0;
		if (all_dead || (harmless && (invasion.beaten > 0 || invasion.kept_out))) {
			defended = MIN(defended + (double)rules["defence"], (double)rules["defences_most"]);
			tell("The attack is beaten off! People are proud of their town");
			update_morale();
			changed = true;
		}
	}
}
