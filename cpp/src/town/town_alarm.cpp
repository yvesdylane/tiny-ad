// The alarm: who leaves their work when people are attacked, and who hides.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

Dictionary get_rules() {
	return Rules::get("alarm");
}

} // namespace

/// The nearest building where people are safe together.
const Place *Town::find_shelter(const Vector3 &near) const {
	const Place *best = nullptr;
	for (const std::unique_ptr<Place> &place : places) {
		const String kind = place->node->get_kind();
		if (place->built && !place->gone && (kind == "town_centre" || kind == "camp") && (!best || place->node->get_position().distance_to(near) < best->node->get_position().distance_to(near))) {
			best = place.get();
		}
	}
	return best;
}

/// Whether someone stays at the town centre until it is over.
bool Town::hides(const Person *person) const {
	return alert >= 3 && !person->is_brave() && !person->formed && !person->refusing && person->school_days <= 0 && !person->on_walls;
}

void Town::hide(Person *person) {
	const Place *shelter = find_shelter(person->get_position());
	const Vector3 goal = shelter ? get_door(shelter) : get_square();
	if (person->get_position().distance_to(goal) < 14) {
		rest(person, 2);
		person->stage = Person::WAITING;
		person->trouble = "Waits until the alarm is over";
		return;
	}
	const Vector3 home = person->home;
	std::vector<Vector3> taken = get_taken_places({ person });
	gather(person, find_room(goal, taken));
	person->home = person->task == "idle" ? person->home : home;
	if (person->stage == Person::WALKING) {
		person->runs = true;
		person->node->set_animation("run");
	}
}

/// People are attacked. How strong both sides are says how much of the town comes, unless the player said it.
void Town::call_town(const Vector3 &place, Fighter *enemy, double danger, double help, int count) {
	const Dictionary rules = get_rules();
	double all = 0;
	for (const std::unique_ptr<Person> &person : people) {
		all += person->is_brave() && person->school_days <= 0 ? measure_strength(person.get()) : 0.0;
	}
	const Creature *creature = enemy->as_creature();
	const Invasion *invasion = creature ? find_invasion(creature) : nullptr;
	const bool big = (creature && creature->kind->is_boss() && territory.has(place)) || (invasion && invasion->size >= (int)rules["many"]);
	const int level = big || (count >= (int)rules["few"] && danger > all) ? 3 : help >= danger * (double)rules["strong"] ? 1 : 2;
	alert_quiet = 0;
	alert_place = place;
	const int before = alert;
	alert = alert_wanted >= 0 ? alert_wanted : MAX(alert, level);
	if (alert > before) {
		static const char *TELLS[] = { "", "People are attacked. They are strong enough alone", "Alarm! Groups on call come to help", "The town is in danger! All groups on call come, and workers go to the town centre" };
		tell(TELLS[alert]);
		changed = true;
	}
	if (alert >= 3 && before < 3) {
		set_alarm_hiding();
	}
	if (alert < 2) {
		return;
	}
	// The nearest first
	std::vector<std::pair<float, Squad *>> ready;
	for (const std::unique_ptr<Squad> &squad : squads) {
		if (!squad->on_call || squad->called || squad->met || squad->retreats || !squad->targets.empty() || squad->behaviour == Squad::PASSIVE) {
			continue;
		}
		Vector3 middle;
		int able = 0;
		for (const Person *person : get_members(squad.get())) {
			if (is_able(person)) {
				middle += person->get_position();
				able++;
			}
		}
		if (able > 0) {
			ready.push_back({ (middle / able).distance_to(place), squad.get() });
		}
	}
	std::sort(ready.begin(), ready.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &[away, squad] : ready) {
		if (alert < 3 && help >= danger * (double)rules["enough"]) {
			return;
		}
		for (const Person *person : get_members(squad)) {
			help += is_able(person) ? measure_strength(person) : 0.0;
		}
		const std::vector<Person *> members = get_members(squad);
		if (away < 12 && std::any_of(members.begin(), members.end(), [](const Person *person) { return person->formed; })) {
			continue; // they stand there already, and fight as they were told
		}
		summon(squad, place, enemy);
	}
}

/// Whether someone can leave what they do for their group.
bool Town::is_able(const Person *person) {
	return !person->refusing && person->school_days <= 0 && !person->on_walls && !person->enemy && !person->recovers && person->get_health_share() > 0.3;
}

/// A group comes in its formation, and remembers where it was.
void Town::summon(Squad *squad, const Vector3 &place, Fighter *enemy) {
	const std::vector<Person *> members = get_members(squad);
	const bool stood = std::any_of(members.begin(), members.end(), [](const Person *person) { return person->formed; });
	const Vector3 post = squad->post;
	const float turn = squad->goal_turn;
	std::vector<Person *> able;
	std::copy_if(members.begin(), members.end(), std::back_inserter(able), is_able);
	Vector3 middle;
	for (Person *person : able) {
		middle += person->get_position() / able.size();
	}
	if (!stood) {
		squad->place = Vector3(middle.x, 0, middle.z);
	}
	for (Person *person : able) {
		if (!person->formed) {
			person->gathering = person->runs = false;
			person->formed = true;
			person->spot = person->get_position();
			decide(person);
		}
	}
	share_items(); // those who worked take a weapon
	squad->stood = stood;
	squad->earlier_post = post;
	squad->earlier_turn = turn;
	squad->called = true;
	squad->met = squad->baited = false;
	squad->waits = squad->met_for = 0;
	squad->post = paths.get_open_place(place);
	squad->goal_turn = Math::atan2(squad->place.x - place.x, squad->place.z - place.z);
	squad->turn = squad->goal_turn;
	squad->shape = 0;
	squad->looks = 0;
	squad->targets.clear();
	if (enemy) {
		squad->targets.push_back(enemy);
	} else {
		lead(squad, squad->post);
	}
	changed = true;
}

/// Those who don't fight run to the town centre. What they do inside a building can go on.
void Town::set_alarm_hiding() {
	for (const std::unique_ptr<Person> &person : people) {
		if (hides(person.get()) && !person->inside && !person->enemy && !person->runs) {
			hide(person.get());
		}
	}
}

/// The player raises or lowers it. Without an enemy, all groups come to the town centre.
void Town::set_alarm(int level) {
	const int before = alert;
	alert_wanted = level;
	alert_quiet = 0;
	if (level == 0) {
		end_alarm();
		return;
	}
	alert = level;
	if (before == 0) {
		alert_place = get_square();
	}
	if (level < 3 && before == 3) {
		for (const std::unique_ptr<Person> &person : people) {
			if (person->stage == Person::WAITING) {
				person->seconds = 0;
			}
		}
	}
	if (level == 3) {
		set_alarm_hiding();
	}
	const std::vector<Fighter *> attackers = find_attackers();
	for (const std::unique_ptr<Squad> &squad : squads) {
		const std::vector<Person *> members = get_members(squad.get());
		if (level >= 2 && squad->on_call && !squad->called && !squad->met && !squad->retreats && squad->targets.empty() && std::any_of(members.begin(), members.end(), is_able)) {
			summon(squad.get(), alert_place, attackers.empty() ? nullptr : attackers[0]);
		} else if (level < 2 && squad->called) {
			send_back(squad.get());
		}
	}
	static const char *TELLS[] = { "", "Alarm level 1: nobody else comes", "Alarm level 2: groups on call come", "Alarm level 3: all groups on call come, and workers go to the town centre" };
	tell(TELLS[level]);
	changed = true;
}

/// A group that came to help goes back to where it was, or to its work.
void Town::send_back(Squad *squad) {
	squad->called = squad->met = squad->baited = false;
	squad->targets.clear();
	if (!squad->stood) {
		break_up(squad);
		return;
	}
	squad->post = squad->earlier_post;
	squad->goal_turn = squad->earlier_turn;
	squad->shape = 0;
	if (!lead(squad, squad->post)) {
		squad->post = squad->place;
	}
}

void Town::end_alarm() {
	if (alert == 0 && alert_wanted <= 0) {
		alert_wanted = -1;
		return;
	}
	const bool called = alert >= 2;
	alert = 0;
	alert_wanted = -1;
	for (const std::unique_ptr<Squad> &squad : squads) {
		if (squad->called) {
			send_back(squad.get());
		}
	}
	for (const std::unique_ptr<Person> &person : people) { // those who waited can go
		if (person->stage == Person::WAITING || (person->stage == Person::RESTING && !person->is_idle())) {
			person->seconds = 0;
		}
	}
	if (called) {
		tell("The alarm is over. Everyone goes back");
	}
	changed = true;
}

void Town::advance_alarm(double delta) {
	if (alert == 0) {
		return;
	}
	alert_quiet += delta;
	if (std::any_of(squads.begin(), squads.end(), [](const std::unique_ptr<Squad> &squad) { return squad->called && (squad->met || !squad->targets.empty()); })) {
		alert_quiet = 0;
	}
	if (alert_wanted > 1 || alert_quiet < (double)get_rules()["over"]) {
		return; // what the player raised only the player ends
	}
	if (find_attackers().empty()) {
		end_alarm();
	} else {
		alert_quiet = 0;
	}
}
