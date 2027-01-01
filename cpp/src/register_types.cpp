#include "game/game.h"
#include "game/link_check.h"
#include "game/town_camera.h"
#include "models/creature_model.h"
#include "models/citizen.h"
#include "models/citizen_crowd.h"
#include "models/machine.h"
#include "models/world_model.h"
#include "people/person_check.h"
#include "people/person_class.h"
#include "rules/rules.h"
#include "screens/ui_kit.h"
#include "town/town.h"
#include "town/town_check.h"

#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

static void initialize_tinyad(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	GDREGISTER_CLASS(Citizen);
	GDREGISTER_CLASS(CitizenCrowd);
	GDREGISTER_ABSTRACT_CLASS(WorldModel);
	GDREGISTER_CLASS(Building);
	GDREGISTER_INTERNAL_CLASS(Machine);
	GDREGISTER_CLASS(NatureObject);
	GDREGISTER_CLASS(ItemModel);
	GDREGISTER_CLASS(CreatureModel);
	GDREGISTER_INTERNAL_CLASS(Town);
	GDREGISTER_INTERNAL_CLASS(TownCamera);
	GDREGISTER_CLASS(Game);
#ifdef DEBUG_ENABLED
	GDREGISTER_CLASS(PersonCheck);
	GDREGISTER_CLASS(TownCheck);
	GDREGISTER_CLASS(LinkCheck);
#endif
}

static void uninitialize_tinyad(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	Citizen::free_library();
	CreatureModel::free_library();
	CreatureKind::free_library();
	WorldModel::free_library();
	PersonClass::free_library();
	Rules::free_library();
	ui::free_library();
}

extern "C" {
GDExtensionBool GDE_EXPORT tinyad_init(GDExtensionInterfaceGetProcAddress get_proc_address,
		GDExtensionClassLibraryPtr library, GDExtensionInitialization *initialization) {
	GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
	init.register_initializer(initialize_tinyad);
	init.register_terminator(uninitialize_tinyad);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init.init();
}
}
