#include "citizen.h"
#include "citizen_crowd.h"
#include "game.h"
#include "town.h"
#include "town_camera.h"
#include "ui_kit.h"
#include "world_model.h"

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
	GDREGISTER_CLASS(NatureObject);
	GDREGISTER_INTERNAL_CLASS(Town);
	GDREGISTER_INTERNAL_CLASS(TownCamera);
	GDREGISTER_CLASS(Game);
}

static void uninitialize_tinyad(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	Citizen::free_library();
	WorldModel::free_library();
	Town::free_library();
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
