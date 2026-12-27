// Old books: they lie in ruins, someone carries them home, and someone reads them at school. Some push a field,
// others tell of a building that nobody knew.
#include "town/town.h"
#include "rules/rules.h"

#include <algorithm>

using namespace godot;

namespace {

const Vector3 UP = Vector3(0, 1, 0);

Dictionary get_rules() {
	return Rules::get("books");
}

} // namespace

/// Its name, what it does and what it needs. A book is a field and how good it is, such as "farming 2",
/// or one of the secret ones, such as "herbs".
Dictionary Town::describe_book(const String &book) {
	const Dictionary secret = Dictionary(get_rules()["secret"]).get(book, Dictionary());
	if (secret.has("about")) {
		return secret;
	}
	if (!secret.is_empty()) {
		const String name = Rules::get_building(secret["building"])["name"];
		Dictionary result = secret.duplicate();
		result["about"] = "Tells how to build something that nobody here knows: the " + name.to_lower() + ".";
		return result;
	}
	const String field = book.get_slice(" ", 0), name = Dictionary(Rules::get("fields")[field])["name"];
	const Array kinds = get_rules()["field"];
	Dictionary result = Dictionary(kinds[CLAMP(book.get_slice(" ", 1).to_int(), 1, (int)kinds.size()) - 1]).duplicate();
	result["name"] = String(result["name"]) + " book of " + name.to_lower();
	result["about"] = vformat("Brings %d points for %s.", result["points"], name.to_lower());
	result["icon"] = Dictionary(Rules::get("fields")[field])["icon"];
	result["field"] = field;
	return result;
}

bool Town::is_known(const String &building) const {
	const Dictionary rules = Rules::get_building(building);
	return all_known || !rules.has("book") || known.has(rules["book"]);
}

Source *Town::add_book(const String &book, const Vector3 &place) {
	Source *source = add_nature("book", 1, place, 0);
	source->book = book;
	return source;
}

/// Old walls around the town, each with a book. The farther away, the better. simple is how many have a
/// book of a field, or -1 for what the rules say. Secret books that the map does not have yet come too.
void Town::add_ruins(int simple) {
	Array secret = Dictionary(get_rules()["secret"]).keys();
	for (int i = secret.size() - 1; i >= 0; i--) {
		if (placed_secrets.has(secret[i]) || Dictionary(Dictionary(get_rules()["secret"])[secret[i]]).has("in_towns")) {
			secret.remove_at(i);
		}
	}
	if (all_known || (secret.is_empty() && simple == 0)) {
		return;
	}
	placed_secrets.append_array(secret);
	if (paths_changed) {
		find_paths();
	}
	std::vector<Vector3> spots;
	const float reach = get_map_size() * 0.44;
	const int count = (simple < 0 ? (int)get_rules()["simple_in_ruins"] : simple) + secret.size();
	for (int i = 0; i < 800 && (int)spots.size() < count; i++) {
		const Vector3 spot = Vector3(random->randf_range(-reach, reach), 0, random->randf_range(-reach, reach));
		const float apart = get_map_size() * (0.25 - i * 0.00025); // closer when there is little room
		const bool near_other = std::any_of(spots.begin(), spots.end(), [&](const Vector3 &other) { return other.distance_to(spot) < apart; });
		bool inside = false; // the book lies a few steps from the walls
		for (int side = 0; side < 8; side++) {
			inside = inside || territory.has(spot + Vector3(12, 0, 0).rotated(UP, side * Math::TAU / 8));
		}
		if (is_on_map(spot, 0.44) && !near_other && !inside && !territory.has(spot) && !find_ruler(spot, 10) && !find_monster_town(spot, 10) && is_free("town_centre", spot, 0) && paths.get_open_place(spot) == spot) {
			spots.push_back(spot);
		}
	}
	const Vector3 middle = territory.get_middle();
	std::sort(spots.begin(), spots.end(), [&](const Vector3 &a, const Vector3 &b) { return a.distance_to(middle) < b.distance_to(middle); });
	const Array names = fields.keys();
	for (size_t i = 0; i < spots.size(); i++) {
		const float turn = random->randf_range(0, Math::TAU);
		const NatureObject *ruin = add_ruin(1 + i % 2, spots[i], turn);
		const int from_end = (int)(spots.size() - i) - 1;
		const String book = from_end < secret.size() ? (String)secret[secret.size() - 1 - from_end] : String(names[random->randi() % names.size()]) + " 1";
		add_book(book, spots[i] + Vector3(0, 0, ruin->get_bounds().position.z - 1.5).rotated(UP, turn));
	}
	paths_changed = true;
}

NatureObject *Town::add_ruin(int variant, const Vector3 &position, float turn) {
	NatureObject *ruin = memnew(NatureObject);
	ruin->set_kind("ruin");
	ruin->set_variant(variant);
	ruin->set_position(position);
	ruin->set_rotation(Vector3(0, turn, 0));
	world->add_child(ruin);
	return ruin;
}

void Town::take_book(Person *person) {
	Source *source = person->source;
	person->book = source->book;
	tell(String(describe_book(source->book)["name"]) + String(": someone brings it home"));
	source->book = "";
	use_up(source);
	show_items(person);
	if (!go_back(person)) {
		assign({ person }, "idle");
		person->last_task = "";
		decide(person);
	}
}

/// Where a book goes: to a school, or to the town centre until there is one.
Place *Town::find_book_place(const Vector3 &from) const {
	Place *best = nullptr;
	float least = 1e9;
	for (const std::unique_ptr<Place> &place : places) {
		const String kind = place->node->get_kind();
		const float away = place->node->get_position().distance_to(from) + (kind == "school" ? 0 : 1e5);
		if (place->built && (kind == "school" || kind == "town_centre" || kind == "camp") && away < least) {
			least = away;
			best = place.get();
		}
	}
	return best;
}

void Town::bring_book(Person *person) {
	books.push_back(person->book);
	tell(String(describe_book(person->book)["name"]) + (has_building("school") ? " waits at the school" : " waits until there is a school"));
	person->book = "";
	show_items(person);
	changed = true;
}

/// The book of someone who died lies where they fell.
void Town::drop_book(Person *person) {
	if (!person->book.is_empty()) {
		add_book(person->book, person->node->get_position());
		person->book = "";
	}
	stop_reading(person);
}

String Town::find_missing_to_read(const String &book) const {
	const Dictionary rules = describe_book(book);
	if (!has_building("school", rules["school"])) {
		return "Needs a school of level " + itos(rules["school"]);
	}
	Dictionary needs;
	needs["general"] = rules["general"];
	return find_missing_level(needs);
}

/// The best scholar, or someone without work who knows the most.
Person *Town::find_reader() const {
	Person *best = nullptr;
	const auto get_worth = [](const Person *person) { return person->get_skill_level("knowledge") + (person->is_scholar() ? 100 : 0); };
	const bool room = count_students() < count_school_places();
	for (const std::unique_ptr<Person> &person : people) {
		const bool studies = person->task == "study" && person->place && person->school_days <= 0;
		const bool free = studies || (room && person->school_days <= 0 && (person->is_idle() || person->is_scholar()));
		if (free && !person->refusing && !person->enemy && (!best || get_worth(person.get()) > get_worth(best))) {
			best = person.get();
		}
	}
	return best;
}

void Town::read(const String &book) {
	const String missing = find_missing_to_read(book);
	Person *reader = missing.is_empty() ? find_reader() : nullptr;
	const int number = books.find(book);
	if (!reader || number < 0) {
		tell(!missing.is_empty() ? missing : String("Nobody is free to read, or the school is full"));
		return;
	}
	books.remove_at(number);
	reader->reads = book;
	send_to_school(reader, get_rules()[reader->is_scholar() ? "scholar_days" : "days"]);
	changed = true;
}

/// Called away before the end, so the book waits for the next one.
void Town::stop_reading(Person *person) {
	if (!person->reads.is_empty()) {
		books.push_back(person->reads);
		person->reads = "";
	}
}

void Town::finish_book(Person *person) {
	const String book = person->reads;
	person->reads = "";
	const Dictionary rules = describe_book(book);
	if (rules.has("field")) {
		raise_field(rules["field"], rules["points"]);
		tell(String(rules["name"]) + vformat(" is read: %d points", rules["points"]));
	} else {
		known[book] = true;
		tell(String(rules["name"]) + " is read. " + (rules.has("opens") ? String(rules["opens"]) : "You can build a " + String(Rules::get_building(rules["building"])["name"]).to_lower() + " now"));
	}
	changed = true;
}
