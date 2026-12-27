#include "town/creature_kind.h"
#include "rules/rules.h"

#include <map>
#include <memory>

using namespace godot;

namespace {

const char *STATS[] = { "health", "strength", "speed", "defence" };
const char *WHEN[] = { "always", "fighting", "hurt", "group", "alone", "many", "each", "gang", "home", "flying", "loaded", "first", "hit", "kill" };
const char *MODES[] = { "run", "defend", "warn", "attack", "sleep" };

template <size_t N>
int find_number(const char *const (&names)[N], const String &name) {
	for (size_t i = 0; i < N; i++) {
		if (name == names[i]) {
			return i;
		}
	}
	ERR_FAIL_V_MSG(0, "data/creatures.json has an unknown word: " + name);
}

std::map<String, std::unique_ptr<Ability>> all_abilities;
std::map<String, std::unique_ptr<CreatureKind>> all_kinds;

const Ability *find_ability(const String &id) {
	std::unique_ptr<Ability> &ability = all_abilities[id];
	if (!ability) {
		const Dictionary rules = Rules::get("abilities")[id];
		ability = std::make_unique<Ability>();
		ability->id = id;
		ability->name = rules["name"];
		ability->about = rules["about"];
		ability->skill = rules.get("skill", "");
		ability->when = Ability::When(find_number(WHEN, rules.get("when", "always")));
		ability->value = rules.get("value", 0);
		for (int i = 0; i < 4; i++) {
			ability->stats[i] = rules.get(STATS[i], 0);
		}
		ability->damage = rules.get("damage", 0);
		ability->less = rules.get("less", Dictionary());
		ability->heals = rules.get("heals", 0);
		ability->pulse = rules.get("pulse", 0);
		ability->again = rules.get("again", 0);
		ability->seconds = rules.get("seconds", 0);
		ability->holds = rules.get("holds", false);
		ability->blinds = rules.get("blinds", false);
		ability->picture = rules.get("picture", "");
		ability->rules = rules;
	}
	return ability.get();
}

} // namespace

const CreatureKind &CreatureKind::find(const String &id) {
	std::unique_ptr<CreatureKind> &kind = all_kinds[id];
	if (!kind) {
		const Dictionary rules = Rules::get("creatures")[id];
		const Array stats = rules["stats"], group = rules["group"], steps = rules["steps"];
		const Array away = rules.get("away", Rules::get("wild")["from_buildings"]), all = rules.get("abilities", Array());
		kind = std::make_unique<CreatureKind>();
		kind->id = id;
		kind->name = rules["name"];
		kind->about = rules["about"];
		for (int i = 0; i < 4; i++) {
			kind->stats[i] = stats[i];
		}
		kind->mode = Mode(find_number(MODES, rules["mode"]));
		kind->least = group[0];
		kind->most = group[1];
		kind->sight = rules.get("sight", kind->sight);
		kind->shy = rules.get("shy", kind->shy);
		kind->near = rules.get("near", kind->near);
		kind->flight = rules.get("flight", kind->flight);
		kind->roam = rules["roam"];
		kind->chase = rules.get("chase", kind->chase);
		kind->patience = rules.get("patience", kind->patience);
		kind->breath = rules.get("breath", kind->breath);
		kind->blow = rules.get("blow", kind->blow);
		kind->reach = rules.get("reach", kind->reach);
		kind->girth = rules.get("girth", kind->girth);
		kind->together = rules.get("together", kind->together);
		kind->gives_up = rules.get("gives_up", kind->gives_up);
		kind->only_if_more = rules.get("only_if_more", false);
		kind->keeps = rules.get("keeps", 0);
		kind->leather = rules.get("leather", 0);
		kind->shoots = rules.get("shoots", false);
		kind->flies = rules.get("flies", false);
		kind->steals = rules.get("steals", false);
		kind->lair = rules.get("lair", "");
		kind->area = rules.get("area", 0);
		kind->hunts = rules.get("hunts", Array());
		kind->realm = rules.get("realm", 0);
		kind->roams_from = rules.get("roams_from", 0);
		kind->chase = kind->is_boss() ? kind->area : kind->chase;
		kind->heads = rules.get("heads", 1);
		kind->breaks = rules.get("breaks", 0);
		kind->revenge = rules.get("revenge", 0);
		kind->wakes = rules.get("wakes", Dictionary());
		kind->brings = rules.get("brings", Dictionary());
		if (rules.has("raid")) {
			const Dictionary raid = rules["raid"];
			kind->raid_from = raid["from"];
			kind->raid_every = raid["every"];
			kind->raid_eats = raid["eats"];
			kind->raid_if = raid["if"];
		}
		kind->ring = rules["ring"];
		for (int i = 0; i < 2; i++) {
			kind->steps[i] = steps[i];
			kind->away[i] = away[i];
		}
		for (int i = 0; i < all.size(); i++) {
			kind->abilities.push_back(find_ability(all[i]));
		}
	}
	return *kind;
}

void CreatureKind::free_library() {
	all_kinds.clear();
	all_abilities.clear();
}
