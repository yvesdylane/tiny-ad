// What creatures can do besides their blows: traits, skills, and what those leave on others.
#include "town/town.h"
#include "models/fire.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const double PAUSE = 6; // seconds that a group waits after a throw, before another one of it throws
const float SIDE = 16; // how near others are who fight side by side

double add_up(const std::vector<Effect> &effects, int stat) {
	double sum = 0;
	for (const Effect &effect : effects) {
		sum += effect.from->stats[stat] * effect.times;
	}
	return sum;
}

} // namespace

double Fighter::get_added(int stat) const {
	return effects.empty() ? 0 : add_up(effects, stat);
}

bool Fighter::is_held() const {
	return std::any_of(effects.begin(), effects.end(), [](const Effect &effect) { return effect.from->holds; });
}

bool Fighter::is_blinded() const {
	return std::any_of(effects.begin(), effects.end(), [](const Effect &effect) { return effect.from->blinds; });
}

/// An effect that someone has already begins again, and adds up as often as its value says.
void Town::give_effect(Fighter *who, const Ability *ability) {
	for (Effect &effect : who->effects) {
		if (effect.from == ability) {
			effect.seconds = ability->seconds;
			effect.times = CLAMP(effect.times + 1, 1, MAX((int)ability->value, 1));
			return;
		}
	}
	Effect effect;
	effect.from = ability;
	effect.seconds = ability->seconds;
	if (!ability->picture.is_empty()) {
		effect.node = CreatureModel::make_thing(ability->picture);
		who->get_body()->add_child(effect.node);
	}
	who->effects.push_back(effect);
	Person *person = who->as_person();
	if (person && ability->holds && person->stage == Person::WALKING) {
		person->node->set_animation("idle");
	}
	changed = true;
}

void Town::clear_effects(Fighter *who) {
	for (Effect &effect : who->effects) {
		effect.seconds = 0;
	}
	advance_effects(who, 0);
}

void Town::advance_effects(Fighter *who, double delta) {
	if (who->effects.empty()) {
		return;
	}
	const bool held = who->is_held();
	for (size_t i = who->effects.size(); i > 0; i--) {
		Effect &effect = who->effects[i - 1];
		if ((effect.seconds -= delta) <= 0) {
			if (effect.node) {
				effect.node->queue_free();
			}
			who->effects.erase(who->effects.begin() + i - 1);
			changed = true;
		}
	}
	Person *person = who->as_person();
	if (person && held && !who->is_held() && !person->gone && person->stage == Person::WALKING) {
		person->node->set_animation(person->runs ? "run" : "walk");
	}
}

/// Adds up what the traits of a creature do at this moment.
void Town::update_traits(Creature *creature) {
	std::fill(creature->added, creature->added + 4, 0.0);
	creature->added_damage = 0;
	if (creature->kind->abilities.empty()) {
		return;
	}
	const Vector3 here = creature->get_position();
	const bool fights = creature->stage == Creature::FIGHTING;
	const int others = count_near(creature, SIDE) - 1;
	const int enemies = std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other->stage == Creature::FIGHTING && other->enemy && other->enemy->as_creature() && other->enemy->as_creature()->group == creature->group; }) + std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->enemy && person->enemy->as_creature() && person->enemy->as_creature()->group == creature->group; });
	const int gang = !fights ? 0 : std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other->stage == Creature::FIGHTING && other->enemy == creature->enemy; });
	for (const Ability *ability : creature->kind->abilities) {
		double times = 0;
		switch (ability->when) {
			case Ability::ALWAYS: times = 1; break;
			case Ability::FIGHTING: times = fights; break;
			case Ability::HURT: times = creature->get_health_share() <= ability->value; break;
			case Ability::GROUP: times = others >= ability->value; break;
			case Ability::EACH: times = MIN((double)others, ability->value); break;
			case Ability::ALONE: times = enemies == 1; break;
			case Ability::MANY: times = enemies >= ability->value; break;
			case Ability::GANG: times = gang >= ability->value; break;
			case Ability::HOME: times = here.distance_to(creature->group->home) <= ability->value; break;
			case Ability::FLYING: times = creature->in_air; break;
			case Ability::LOADED: times = creature->loot_amount > 0; break;
			case Ability::FIRST: times = fights && creature->fresh; break;
			case Ability::HIT: case Ability::KILL: break; // these come with a blow
		}
		if (!ability->skill.is_empty() || times <= 0) {
			continue;
		}
		for (int i = 0; i < 4; i++) {
			creature->added[i] += ability->stats[i] * times;
		}
		creature->added_damage += ability->damage * times;
	}
}

/// How many living ones of its kind are there, with itself.
int Town::count_near(const Creature *creature, float reach) const {
	const Vector3 here = creature->get_position();
	return std::count_if(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &other) { return other->is_alive() && other->kind == creature->kind && other->get_position().distance_to(here) < reach; });
}

/// Uses the first skill that is ready. One that takes a while keeps the creature busy.
void Town::use_skills(Creature *creature) {
	const Vector3 here = creature->get_position();
	const float away = here.distance_to(creature->enemy->get_position()) - creature->enemy->get_girth();
	for (size_t i = 0; i < creature->waits.size(); i++) {
		const Ability *ability = creature->kind->abilities[i];
		if (ability->skill.is_empty() || creature->waits[i] > 0) {
			continue;
		}
		const double again = ability->again > 0 ? ability->again : 1e9;
		const String name = Person::with_article(creature->kind->name.to_lower());
		if (ability->skill == "call") { // others of its kind that don't fight yet
			std::vector<Creature *> others;
			for (const std::unique_ptr<Creature> &other : creatures) {
				if (other->kind == creature->kind && other->is_alive() && other->stage != Creature::FIGHTING && other->get_position().distance_to(here) < (double)ability->rules["reach"]) {
					others.push_back(other.get());
				}
			}
			if (others.empty()) {
				continue;
			}
			std::sort(others.begin(), others.end(), [&](const Creature *a, const Creature *b) { return a->get_position().distance_squared_to(here) < b->get_position().distance_squared_to(here); });
			others.resize(MIN(others.size(), (size_t)(int)ability->rules["count"]));
			for (Creature *other : others) {
				if (other->stage != Creature::FIGHTING) {
					enrage(other, creature->enemy);
				}
			}
			tell(vformat("%s! %s calls others", ability->name, Person::begin_sentence(name)));
			for (const std::unique_ptr<Creature> &other : creatures) { // one of them is enough
				if (other->kind == creature->kind && other->stage == Creature::FIGHTING) {
					other->waits[i] = again;
				}
			}
		} else if (ability->skill == "throw") { // something on the enemy
			const bool has_it = std::any_of(creature->enemy->effects.begin(), creature->enemy->effects.end(), [&](const Effect &effect) { return effect.from == ability; });
			if (has_it || away > (double)ability->rules["reach"]) {
				continue;
			}
			for (const std::unique_ptr<Creature> &other : creatures) { // not one after the other
				if (other->group == creature->group) {
					other->waits[i] = MAX(other->waits[i], MIN(ability->seconds + PAUSE, again));
				}
			}
			creature->waits[i] = again;
			give_effect(creature->enemy, ability);
			act(creature, "attack", 0.9);
		} else if (ability->skill == "cheer") { // itself and those of its kind around it
			const double reach = ability->rules["reach"];
			if (away > 14 || count_near(creature, reach) < (int)ability->rules.get("least", 1)) {
				continue;
			}
			for (const std::unique_ptr<Creature> &other : creatures) {
				if (other->kind == creature->kind && other->stage == Creature::FIGHTING && other->get_position().distance_to(here) < reach) {
					other->waits[i] = again;
					give_effect(other.get(), ability);
				}
			}
			creature->waits[i] = again;
			act(creature, "warn", 1.2);
			tell(ability->name + String("! ") + (String)ability->rules["tells"]);
		} else if (ability->skill == "volley") {
			if (away > creature->kind->reach || creature->blow > 0) {
				continue;
			}
			creature->waits[i] = again;
			creature->arrows = ability->rules["count"];
		} else if (ability->skill == "dive") {
			if (creature->in_air) { // it comes from far away
				creature->dives = true;
			} else { // up first
				creature->soars = ability->rules["soars"];
				creature->way.clear();
				creature->look_again = 0;
			}
			creature->waits[i] = again;
		} else if (ability->skill == "charge") {
			if (away < (double)ability->rules["least"] || creature->is_held()) {
				continue;
			}
			creature->waits[i] = again;
			give_effect(creature, ability);
		} else if (ability->skill == "converge") { // when it can reach someone
			if (away > creature->kind->reach || creature->blow > 0) {
				continue;
			}
			creature->waits[i] = again;
			give_effect(creature, ability);
		} else if (ability->skill == "slow") { // everyone around it, all the time
			for (Fighter *foe : find_foes(here, ability->rules["reach"], creature)) {
				give_effect(foe, ability);
			}
			creature->waits[i] = again;
			continue;
		} else if (ability->skill == "fly") {
			creature->waits[i] = again;
			creature->aloft = ability->rules["flies"];
		} else if (!ability->rules.has("works")) {
			continue;
		} else { // those of the bosses, see finish_cast()
			if (away > (double)ability->rules["reach"] || away < (double)ability->rules.get("least", -100)) {
				continue;
			}
			creature->waits[i] = again;
			cast(creature, ability);
		}
		return;
	}
}

/// Takes the time for a skill, instead of a blow.
void Town::act(Creature *creature, const char *animation, double seconds) {
	creature->acts = seconds;
	creature->blow = 0;
	creature->landed = true;
	creature->node->begin_animation(animation, seconds);
}

/// What a blow or arrow of a creature does besides the wound.
void Town::follow_hit(Creature *creature, Fighter *enemy) {
	creature->fresh = creature->dives = false;
	for (const Ability *ability : creature->kind->abilities) {
		if (ability->when == Ability::HIT && enemy->can_be_hurt()) {
			give_effect(enemy, ability);
		} else if (ability->when == Ability::KILL && !enemy->can_be_hurt()) {
			give_effect(creature, ability);
		}
	}
}

/// Takes what someone carries, and runs home with it.
void Town::steal(Creature *creature, Person *person) {
	creature->loot = person->load;
	creature->loot_amount = person->load_amount;
	hold(person, person->load, 0);
	show_loot(creature);
	tell(vformat("%s stole %d %s. Kill it to get it back", Person::begin_sentence(Person::with_article(creature->kind->name.to_lower())), creature->loot_amount, creature->loot));
	creature->enemy = nullptr;
	update_traits(creature);
	go(creature, paths.find(creature->get_position(), creature->group->home), true);
}

void Town::show_loot(Creature *creature) {
	if (creature->load) {
		creature->load->queue_free();
		creature->load = nullptr;
	}
	if (creature->loot_amount > 0) { // on its back
		creature->load = make_load(creature->loot);
		creature->load->set_position(Vector3(0, creature->node->get_height() * 0.62, creature->kind->girth + 0.55));
		creature->node->add_child(creature->load);
	}
	update_traits(creature);
}

/// What it stole comes back to the town, and all that the group has when it was the last one.
void Town::take_back(Creature *creature) {
	Dictionary found;
	if (creature->loot_amount > 0) {
		found[creature->loot] = creature->loot_amount;
		creature->loot_amount = 0;
		show_loot(creature);
	}
	Dictionary &hoard = creature->group->hoard;
	if (count_alive(creature->group) == 0) {
		const Array kinds = hoard.keys();
		for (int i = 0; i < kinds.size(); i++) {
			found[kinds[i]] = (int)found.get(kinds[i], 0) + (int)hoard[kinds[i]];
		}
		hoard.clear();
	}
	if (found.is_empty()) {
		return;
	}
	const Array kinds = found.keys();
	String all;
	for (int i = 0; i < kinds.size(); i++) {
		all += (i > 0 ? ", " : "") + itos(found[kinds[i]]) + " " + (String)kinds[i];
		stock[kinds[i]] = MAX((int)stock[kinds[i]], MIN((int)stock[kinds[i]] + (int)found[kinds[i]], get_space(kinds[i])));
	}
	tell("You got back " + all + " that was stolen");
}

/// Some come to the town for its food every few days.
void Town::begin_raids() {
	for (const std::unique_ptr<CreatureGroup> &one : groups) {
		CreatureGroup *group = one.get();
		const CreatureKind &kind = CreatureKind::find(group->kind);
		if (group->town != this || kind.raid_every <= 0 || group->raids || !group->found) {
			continue;
		}
		if (group->next_raid == 0) {
			group->next_raid = MAX(day, kind.raid_from) + random->randi_range(0, kind.raid_every / 2);
		}
		const Place *store = day >= group->next_raid && (double)stock["food"] >= kind.raid_if && count_alive(group) >= 2 ? find_store(group->home, "food") : nullptr;
		if (!store) {
			continue;
		}
		group->next_raid = day + kind.raid_every + random->randi_range(0, 2);
		group->raids = true;
		group->raided = get_door(store);
		for (const std::unique_ptr<Creature> &other : creatures) {
			Creature *creature = other.get();
			if (creature->group == group && creature->is_alive() && creature->stage != Creature::FIGHTING) {
				const Vector3 beside = Vector3(random->randf_range(-3, 3), 0, random->randf_range(-3, 3));
				creature->calm = 0;
				creature->seconds = 0;
				go(creature, paths.find(creature->get_position(), paths.get_open_place(group->raided + beside)), false);
				creature->stage = Creature::RAIDING;
			}
		}
		begin_invasion(group);
		tell(Person::begin_sentence(kind.name.to_lower()) + "s are coming for your food", "raid " + kind.id);
	}
}

/// On the way to the store, or eating there.
void Town::raid(Creature *creature, double delta) {
	const CreatureKind &kind = *creature->kind;
	if (creature->corner < creature->way.size()) {
		const double speed = get_speed(creature) * 0.8;
		creature->node->set_animation("run", creature->node->get_pace_for("run", speed, kind.steps[1]));
		if (follow_way(creature, speed * delta, delta * 8)) {
			creature->node->set_animation("graze");
		}
		return;
	}
	if (creature->group->base) {
		plunder(creature, delta);
		return;
	}
	const double before = creature->seconds;
	creature->seconds += delta;
	face(creature, creature->group->raided, delta);
	const double bite = 2; // seconds for one food
	if ((int)(creature->seconds / bite) > (int)(before / bite) && (int)stock["food"] > 0) {
		stock["food"] = (int)stock["food"] - 1;
		changed = true;
	}
	if (creature->seconds >= kind.raid_eats * bite || (int)stock["food"] <= 0) {
		if (Invasion *invasion = find_invasion(creature)) {
			invasion->robbed = true;
		}
		go_home(creature);
	}
}

/// A raid is over when the last one of them has turned back.
void Town::end_raids() {
	for (const std::unique_ptr<CreatureGroup> &group : groups) {
		if (group->town != this) {
			continue;
		}
		group->raids = group->raids && std::any_of(creatures.begin(), creatures.end(), [&](const std::unique_ptr<Creature> &creature) { return creature->group == group.get() && (creature->stage == Creature::RAIDING || creature->stage == Creature::FIGHTING); });
	}
}

/// What one sees of the place where a group lives.
void Town::show_lair(CreatureGroup *group) {
	const String usual = CreatureKind::find(group->kind).lair;
	const String name = group->stage > 0 && usual != "marsh" ? String("fireplace") : usual;
	if (name.is_empty()) {
		return;
	}
	if (!group->lair) {
		group->lair = CreatureModel::make_thing(name);
		group->lair->set_rotation(Vector3(0, group->home.x * 3 + group->home.z, 0)); // any, but always the same
		if (CreatureKind::find(group->kind).is_boss()) {
			group->lair->add_child(CreatureModel::make_thing(name + String("_ground")));
		}
		if (name == "camp" || name == "fireplace") {
			group->lair->add_child(fire::make(Transform3D(Basis().scaled(Vector3(1, 1, 1) * 0.9), Vector3(0, 0.25, 0))));
		}
		world->add_child(group->lair);
	}
	group->lair->set_position(group->home);
	const String guarded = CreatureKind::find(group->kind).brings.get("model", "");
	if (!group->treasure && !guarded.is_empty() && count_alive(group) > 0) {
		group->treasure = CreatureModel::make_thing(guarded);
		group->treasure->set_position(group->home + Vector3(0, 0, 9).rotated(Vector3(0, 1, 0), group->home.x));
		world->add_child(group->treasure);
	}
}
