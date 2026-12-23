#include "citizen.h"
#include "citizen_crowd.h"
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
}

static void uninitialize_tinyad(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	Citizen::free_library();
	WorldModel::free_library();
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
