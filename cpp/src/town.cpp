#include "town.h"

#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <algorithm>

using namespace godot;

namespace {

const int MASK_SIZE = 256;

std::unique_ptr<Dictionary> shared_data;

Vector2 flat(const Vector3 &point) {
	return Vector2(point.x, point.z);
}

/// JSON has only one kind of number. This makes the whole ones integers again.
Variant with_integers(const Variant &value) {
	if (value.get_type() == Variant::DICTIONARY) {
		Dictionary dictionary = value;
		const Array keys = dictionary.keys();
		for (int i = 0; i < keys.size(); i++) {
			dictionary[keys[i]] = with_integers(dictionary[keys[i]]);
		}
	} else if (value.get_type() == Variant::ARRAY) {
		Array array = value;
		for (int i = 0; i < array.size(); i++) {
			array[i] = with_integers(array[i]);
		}
	} else if (value.get_type() == Variant::FLOAT && (double)value == Math::floor((double)value)) {
		return (int64_t)(double)value;
	}
	return value;
}

Vector2 get_plot(const String &kind) {
	const Array size = Dictionary(Dictionary(Town::data()["buildings"])[kind])["plot"];
	return Vector2(size[0], size[1]);
}

/// The corners of a building's plot, on the ground.
void get_corners(const String &kind, const Vector3 &position, float turn, Vector2 corners[4]) {
	const Vector2 half = get_plot(kind) / 2;
	const Vector2 signs[] = { Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1) };
	for (int i = 0; i < 4; i++) {
		corners[i] = flat(position) + (signs[i] * half).rotated(-turn);
	}
}

/// Two rectangles overlap unless a line along one of their sides separates them.
bool overlap(const Vector2 a[4], const Vector2 b[4]) {
	for (const Vector2 *shape : { a, b }) {
		for (int side = 0; side < 2; side++) {
			const Vector2 axis = (shape[side + 1] - shape[side]).normalized();
			float low[2] = { 1e9, 1e9 }, high[2] = { -1e9, -1e9 };
			for (int i = 0; i < 4; i++) {
				low[0] = MIN(low[0], axis.dot(a[i]));
				high[0] = MAX(high[0], axis.dot(a[i]));
				low[1] = MIN(low[1], axis.dot(b[i]));
				high[1] = MAX(high[1], axis.dot(b[i]));
			}
			if (high[0] <= low[1] + 0.3 || high[1] <= low[0] + 0.3) {
				return false;
			}
		}
	}
	return true;
}

float get_distance_to_path(const Vector2 &point, const Vector2 &from, const Vector2 &to) {
	const Vector2 along = to - from;
	const float share = CLAMP((point - from).dot(along) / MAX(along.length_squared(), 0.01f), 0.0f, 1.0f);
	return point.distance_to(from + along * share);
}

} // namespace

const Dictionary &Town::data() {
	if (!shared_data) {
		shared_data = std::make_unique<Dictionary>(with_integers(JSON::parse_string(FileAccess::get_file_as_string("res://data/sample_game.json"))));
		ERR_FAIL_COND_V_MSG(shared_data->is_empty(), *shared_data, "data/sample_game.json has a mistake in it.");
	}
	return *shared_data;
}

void Town::free_library() {
	shared_data.reset();
}


void Town::begin(const String &start_name, const Dictionary &saved) {
	random.instantiate();
	random->randomize();
	start = Dictionary(data()["starts"])[start_name];
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		stock[name] = (int)start[name];
	}
	fields = Dictionary(start["fields"]).duplicate(true);
	day = start["day"];
	religion = start["religion"];
	const Dictionary parts = start["morale_parts"];
	food_part = good_food_days = parts["food"];
	losses = parts["losses"];
	const Array automatic = Dictionary(data()["ration"])["automatic"];
	for (int i = 0; i < 3; i++) {
		automatic_rations[i] = Array(automatic[i])[2];
	}

	const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load(start["scene"]);
	ERR_FAIL_COND(scene.is_null());
	world = Object::cast_to<Node3D>(scene->instantiate());
	if (Node *camera = world->get_node_or_null(NodePath("Camera3D"))) {
		world->remove_child(camera); // the game has its own
		memdelete(camera);
	}
	add_child(world);
	const Array list = start["people_list"];
	const TypedArray<Node> nodes = world->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		if (NatureObject *nature = Object::cast_to<NatureObject>(nodes[i])) {
			add_source(nature);
			continue;
		}
		Building *building = Object::cast_to<Building>(nodes[i]);
		Citizen *citizen = Object::cast_to<Citizen>(nodes[i]);
		if ((building || citizen) && !saved.is_empty()) { // the saved ones come instead
			world->remove_child(Object::cast_to<Node>(nodes[i]));
			memdelete(Object::cast_to<Node>(nodes[i]));
		} else if (building) {
			add_place(building);
		} else if (citizen) {
			Dictionary source;
			if (people.size() < (size_t)list.size()) {
				source = list[people.size()];
			} else if (citizen->get_animation() == "walk") {
				source = Dictionary(Array(data()["soldiers"])[0]).duplicate();
				source["task"] = "patrol";
			} else { // the scene of the full town only says who works
				static const char *WORK[] = { "farm", "farm", "wood", "wood", "mine", "build" };
				const String task = citizen->get_animation() == "work" ? WORK[random->randi() % 6] : "idle";
				source["task"] = task;
				if (task != "idle") {
					Dictionary skills;
					skills[Dictionary(Dictionary(data()["tasks"])[task])["skill"]] = Array::make(random->randi_range(0, 2), random->randi_range(0, 90));
					source["skills"] = skills;
				}
			}
			add_person(citizen, source);
		}
	}
	if (!saved.is_empty()) {
		restore(saved);
	}
	update_morale();
	show_ground();
	show_map();
}

Person *Town::add_person(Citizen *node, const Dictionary &source) {
	people.push_back(std::make_unique<Person>());
	Person *person = people.back().get();
	person->node = node;
	person->home = node->get_position();
	person->title = source.get("name", "Citizen");
	person->task = source.get("task", "idle");
	if (source.has("stats")) {
		const Array stats = source["stats"];
		for (int i = 0; i < 4; i++) {
			person->stats[i] = stats[i];
		}
	} else { // points spread randomly over the four stats, with at least one in each
		const int least = source.get("points", 20);
		for (int &stat : person->stats) {
			stat = 1;
		}
		for (int left = random->randi_range(least, source.get("points_most", least)) - 4; left > 0; left--) {
			person->stats[random->randi() % 4]++;
		}
	}
	if (source.has("skills")) {
		person->skills = Dictionary(source["skills"]).duplicate(true);
	} else if (person->title != "Citizen") { // came with a class, so with its skill
		person->skills[Dictionary(data()["class_skill"])[person->title]] = Array::make(Dictionary(data()["growing"])["own_class_skill"], 0);
	}
	const Array traits = data()["traits"];
	person->traits = source.get("traits", traits[random->randi() % traits.size()]);
	person->node->set_animation("idle");
	person->seconds = random->randf_range(0, 2); // not everyone at the same moment
	return person;
}

Place *Town::add_place(Building *node) {
	places.push_back(std::make_unique<Place>());
	places.back()->node = node;
	return places.back().get();
}

void Town::add_source(NatureObject *node) {
	const Dictionary rules = Dictionary(data()["nature"]).get(node->get_kind(), Dictionary());
	if (rules.is_empty()) {
		return;
	}
	sources.push_back(std::make_unique<Source>());
	Source *source = sources.back().get();
	source->node = node;
	source->kind = node->get_kind();
	source->variant = node->get_variant();
	source->amount = rules["amount"];
}

/// Buildings and thick things are in the way, fields and gates are not.
void Town::find_paths() {
	paths_changed = false;
	paths.begin(get_map_size());
	const TypedArray<Node> nodes = world->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		const WorldModel *model = Object::cast_to<WorldModel>(nodes[i]);
		if (!model || !model->is_visible()) {
			continue;
		}
		const String kind = model->get_kind();
		if (kind == "field" || kind == "gate" || kind == "grass" || kind == "berry_bush" || kind == "tree_stump") {
			continue;
		}
		if (Object::cast_to<Building>(model) || kind.ends_with("deposit") || kind == "rock") {
			paths.close(model->get_transform(), model->get_bounds());
		} else {
			paths.close_spot(model->get_position());
		}
	}
	for (const std::unique_ptr<Person> &person : people) { // their way may be closed now
		if (person->stage == Person::WALKING && !person->way.empty()) {
			walk(person.get(), person->way.back());
		}
	}
}

std::vector<Person *> Town::get_idle() const {
	std::vector<Person *> idle;
	for (const std::unique_ptr<Person> &person : people) {
		if (person->is_idle()) {
			idle.push_back(person.get());
		}
	}
	return idle;
}

int Town::count_working(const String &task) const {
	return std::count_if(people.begin(), people.end(), [&](const std::unique_ptr<Person> &person) { return person->task == task && person->school_days <= 0; });
}

int Town::get_by_level(const Place *place, const Array &by_level) const {
	return by_level[CLAMP(place->node->get_level(), 1, (int)by_level.size()) - 1];
}

int Town::get_room() const {
	int room = 0;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary information = Dictionary(data()["buildings"])[place->node->get_kind()];
		if (place->built && information.has("room")) {
			room += get_by_level(place.get(), information["room"]);
		}
	}
	return room;
}

int Town::get_space(const String &resource) const {
	const Dictionary stores = data()["stores"];
	int space = 0;
	for (const std::unique_ptr<Place> &place : places) {
		const Dictionary store = stores.get(place->node->get_kind(), Dictionary());
		if (place->built && (store.has(resource) || store.has("all"))) {
			space += get_by_level(place.get(), store.has("all") ? store["all"] : store[resource]);
		}
	}
	return space;
}

int Town::get_field_level(const String &field) const {
	return Array(fields.get(field, Array::make(1, 0)))[0];
}

int Town::get_field_percent(const String &field) const {
	return Array(fields.get(field, Array::make(1, 0)))[1];
}

bool Town::has_building(const String &kind) const {
	return std::any_of(places.begin(), places.end(), [&](const std::unique_ptr<Place> &place) { return place->built && place->node->get_kind() == kind; });
}

int Town::count_students() const {
	return std::count_if(people.begin(), people.end(), [](const std::unique_ptr<Person> &person) { return person->school_days > 0 || person->task == "study"; });
}

int Town::count_school_places() const {
	const Array by_level = Dictionary(Dictionary(data()["buildings"])["school"])["places"];
	int count = 0;
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && place->node->get_kind() == "school") {
			count += get_by_level(place.get(), by_level);
		}
	}
	return count;
}

String Town::find_missing(const Dictionary &cost) const {
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		const int missing = (int)cost.get(name, 0) - (int)stock[name];
		if (missing > 0) {
			return vformat("Needs %d more %s", missing, name);
		}
	}
	return "";
}

void Town::pay(const Dictionary &cost, int sign) {
	for (const char *name : { "food", "wood", "stone", "iron" }) {
		stock[name] = (int)stock[name] - sign * (int)cost.get(name, 0);
	}
}

void Town::set_task(Person *person, const String &task) {
	if (person->gone) {
		return;
	}
	person->task = task;
	person->school_days = 0;
	person->home = person->node->get_position();
	person->gathering = false;
	decide(person);
}

void Town::gather(Person *person, const Vector3 &goal) {
	if (!person->gone) {
		person->gathering = true;
		person->home = goal;
		walk(person, goal);
	}
}

Dictionary Town::get_upgrade_cost(const Place *place) {
	const Array levels = Dictionary(Dictionary(data()["buildings"])[place->node->get_kind()])["levels"];
	Dictionary cost;
	if (place->node->get_level() < levels.size()) {
		const Array next = levels[place->node->get_level()];
		cost["wood"] = next[1];
		cost["stone"] = next[2];
	}
	return cost;
}

Dictionary Town::get_recruit_cost(const Dictionary &kind) {
	Dictionary cost;
	cost["food"] = kind.get("food", 0);
	cost["iron"] = kind.get("iron", 0);
	return cost;
}

namespace {

/// More work for what costs more.
double get_work(const Dictionary &cost) {
	const Dictionary rules = Town::data()["building_work"];
	return (double)rules["seconds"] + (double)rules["per_resource"] * ((int)cost.get("wood", 0) + (int)cost.get("stone", 0));
}

} // namespace

void Town::start_upgrade(Place *place) {
	const Dictionary cost = get_upgrade_cost(place);
	pay(cost);
	place->work = place->work_left = get_work(cost);
}

void Town::stop_work(Place *place) {
	place->work = place->work_left = 0;
	if (place->built) {
		pay(get_upgrade_cost(place), -1);
	} else {
		pay(Dictionary(Dictionary(data()["buildings"])[place->node->get_kind()])["cost"], -1);
		place->gone = true;
		place->node->set_visible(false);
		world->remove_child(place->node);
		add_child(place->node); // out of the way, until the town goes
		const auto here = std::find_if(places.begin(), places.end(), [&](const std::unique_ptr<Place> &other) { return other.get() == place; });
		cancelled.push_back(std::move(*here));
		places.erase(here);
		paths_changed = true;
		show_ground();
		show_map();
	}
	for (const std::unique_ptr<Person> &person : people) {
		if (person->place == place) {
			decide(person.get());
		}
	}
}

void Town::start_recruit(const Dictionary &kind, Place *at) {
	pay(get_recruit_cost(kind));
	recruit = std::make_unique<Recruit>();
	recruit->kind = kind;
	recruit->seconds_left = (double)data()["recruit_seconds"] / (double)Array(data()["level_speed"])[at->node->get_level() - 1];
	recruit->at = at;
}

void Town::stop_recruit() {
	if (recruit) {
		pay(get_recruit_cost(recruit->kind), -1);
		recruit.reset();
	}
}

bool Town::is_free(const String &kind, const Vector3 &position, float turn) const {
	Vector2 mine[4], theirs[4];
	get_corners(kind, position, turn, mine);
	const TypedArray<Node> nodes = world->get_children();
	for (int i = 0; i < nodes.size(); i++) {
		const WorldModel *model = Object::cast_to<WorldModel>(nodes[i]);
		if (!model) {
			continue;
		}
		if (Object::cast_to<Building>(model)) {
			get_corners(model->get_kind(), model->get_position(), model->get_rotation().y, theirs);
		} else if (model->get_kind() == "grass") {
			continue;
		} else {
			const Vector2 center = flat(model->get_position());
			for (int corner = 0; corner < 4; corner++) {
				theirs[corner] = center + Vector2(1.5, 0).rotated(corner * Math::PI / 2);
			}
		}
		if (overlap(mine, theirs)) {
			return false;
		}
	}
	return true;
}

Place *Town::build(const String &kind, const Vector3 &position, float turn) {
	const Dictionary cost = Dictionary(Dictionary(data()["buildings"])[kind])["cost"];
	pay(cost);
	Building *building = memnew(Building);
	building->set_kind(kind);
	building->set_position(position);
	building->set_rotation(Vector3(0, turn, 0));
	world->add_child(building);
	Place *place = add_place(building);
	place->built = false;
	place->work = place->work_left = get_work(cost);
	show_progress(place);
	paths_changed = true;
	show_ground();
	show_map();
	if (count_working("build") == 0) {
		tell("Nobody builds yet. Give someone the Build task");
	}
	for (const std::unique_ptr<Person> &person : people) { // builders without work come at once
		if (person->task == "build" && person->stage == Person::WAITING) {
			person->seconds = 0;
		}
	}
	return place;
}

/// A site grows out of the ground.
void Town::show_progress(Place *place) {
	place->node->set_scale(place->built ? Vector3(1, 1, 1) : Vector3(1, 0.12 + 0.88 * place->get_progress(), 1));
}

void Town::draw_portraits() {
	if (portraits_to_draw > 0 && --portraits_to_draw == 0) { // now that the pose is there
		for (const std::unique_ptr<Person> &person : people) {
			if (person->portrait) {
				person->painter->set_position(Vector3(0, person->model->get_head_height() + 0.32, -4.2));
				person->portrait->set_update_mode(SubViewport::UPDATE_ONCE);
			}
		}
	}
}

Ref<Texture2D> Town::get_portrait(Person *person) {
	if (!person->portrait) {
		SubViewport *viewport = memnew(SubViewport);
		viewport->set_size(Vector2i(192, 192));
		viewport->set_use_own_world_3d(true);
		viewport->set_msaa_3d(Viewport::MSAA_4X);
		viewport->set_update_mode(SubViewport::UPDATE_DISABLED); // until the pose is there
		add_child(viewport);

		Citizen *copy = memnew(Citizen);
		copy->set_sex(person->node->get_sex());
		copy->set_build(person->node->get_build());
		copy->set_hairstyle(person->node->get_hairstyle());
		copy->set_hair_color(person->node->get_hair_color());
		copy->set_skin_color(person->node->get_skin_color());
		copy->set_clothes_color(person->node->get_clothes_color());
		copy->set_far_distance(1000);
		copy->set_rotation(Vector3(0, -0.6, 0));
		viewport->add_child(copy);

		Ref<Environment> environment;
		environment.instantiate();
		environment->set_background(Environment::BG_COLOR);
		environment->set_bg_color(Color(0.56, 0.49, 0.38));
		environment->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
		environment->set_ambient_light_color(Color(1, 0.97, 0.92));
		environment->set_ambient_light_energy(0.75);
		WorldEnvironment *surroundings = memnew(WorldEnvironment);
		surroundings->set_environment(environment);
		viewport->add_child(surroundings);
		DirectionalLight3D *light = memnew(DirectionalLight3D);
		light->set_rotation_degrees(Vector3(-35, 150, 0));
		light->set_param(Light3D::PARAM_ENERGY, 0.7);
		viewport->add_child(light);
		Camera3D *camera = memnew(Camera3D);
		camera->set_rotation(Vector3(0, Math::PI, 0));
		camera->set_fov(11.5);
		viewport->add_child(camera);
		person->portrait = viewport;
		person->model = copy;
		person->painter = camera;
		portraits_to_draw = 3;
	}
	return person->portrait->get_texture();
}

/// Lays grass everywhere, with worn earth around the buildings and between them.
void Town::show_ground() {
	MeshInstance3D *ground = Object::cast_to<MeshInstance3D>(world->get_node_or_null(NodePath("Ground")));
	ERR_FAIL_NULL(ground);
	const float reach = get_map_size() * 1.2;
	const Vector2 square = Vector2(0, -14); // in front of the town centre
	PackedByteArray mask;
	mask.resize(MASK_SIZE * MASK_SIZE);
	uint8_t *pixels = mask.ptrw();
	for (int y = 0; y < MASK_SIZE; y++) {
		for (int x = 0; x < MASK_SIZE; x++) {
			const Vector2 point = (Vector2(x + 0.5, y + 0.5) / MASK_SIZE - Vector2(0.5, 0.5)) * reach;
			float earth = 1.0 - Math::smoothstep(1.5f, 5.0f, get_distance_to_path(point, square, Vector2(0, -reach / 2)));
			earth = MAX(earth, 1.0 - Math::smoothstep(5.0f, 13.0f, point.distance_to(square)));
			for (const std::unique_ptr<Place> &place : places) {
				const String kind = place->node->get_kind();
				if (kind == "wall" || kind == "wall_tower") {
					continue;
				}
				const Vector2 center = flat(place->node->get_position());
				if (center.distance_to(point) > 90) {
					continue;
				}
				const float size = get_plot(kind).length() / 2;
				const Vector2 door = center + Vector2(0, -size * 0.8).rotated(-place->node->get_rotation().y);
				if (kind != "field") {
					earth = MAX(earth, 0.9 * (1.0 - Math::smoothstep(size * 0.55f, size * 1.15f, point.distance_to(center))));
				}
				earth = MAX(earth, 0.8 * (1.0 - Math::smoothstep(0.5f, 4.0f, get_distance_to_path(point, square, door))));
			}
			pixels[y * MASK_SIZE + x] = earth * 255;
		}
	}
	const Ref<Image> image = Image::create_from_data(MASK_SIZE, MASK_SIZE, false, Image::FORMAT_L8, mask);
	Ref<ShaderMaterial> material = ground->get_material_override();
	if (material.is_null()) {
		ResourceLoader *loader = ResourceLoader::get_singleton();
		material.instantiate();
		material->set_shader(loader->load("res://shaders/ground.gdshader"));
		for (const char *name : { "grass", "grass_green", "dirt" }) {
			material->set_shader_parameter(name, loader->load(String("res://assets/ground/") + name + ".jpg"));
		}
		material->set_shader_parameter("reach", reach);
		ground->set_material_override(material);
	}
	material->set_shader_parameter("mask", ImageTexture::create_from_image(image));
}

/// Draws the small map: the town from straight above, once.
void Town::show_map() {
	if (!map) {
		map = memnew(SubViewport);
		map->set_size(Vector2i(320, 320));
		add_child(map);
		Camera3D *camera = memnew(Camera3D);
		camera->set_orthogonal(get_map_size(), 1, 300);
		camera->set_position(Vector3(0, 200, 0));
		camera->set_rotation(Vector3(-Math::PI / 2, Math::PI, 0)); // the same way up as the game's camera
		map->add_child(camera);
	}
	map->set_update_mode(SubViewport::UPDATE_ONCE);
}

Ref<Texture2D> Town::get_map() const {
	return map->get_texture();
}
