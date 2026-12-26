#pragma once

#include "town/town.h"

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

#include <memory>
#include <vector>

namespace godot {

/// What the player holds in the hand, to choose where it goes.
class Placement {
public:
	/// A building, or a whole wall.
	static std::unique_ptr<Placement> make(Town *town, const String &kind, int level = 1);
	/// A building that stands already, to put it somewhere else.
	static std::unique_ptr<Placement> make_move(Town *town, Place *place);
	virtual ~Placement() {}
	Placement(const Placement &) = delete;
	Placement &operator=(const Placement &) = delete;

	const String &get_kind() const { return kind; }
	int get_level() const { return level; }
	virtual bool is_move() const { return false; }
	virtual void move(const Vector3 &place) = 0;
	virtual void turn(float angle) {}
	/// The mouse was pressed at one place and is now at the other.
	virtual void drag(const Vector3 &from, const Vector3 &to) = 0;
	/// A click. Returns false when another one is needed.
	virtual bool click() { return true; }
	/// Why it can't be built like this. Empty when it can.
	virtual String find_trouble() const = 0;
	virtual void build(const std::vector<Person *> &group) = 0;
	virtual String get_advice() const = 0;

protected:
	Placement(Town *town, const String &kind, int level) :
			town(town), kind(kind), level(level) {}
	Building *add_ghost(const String &kind) const;
	/// A flat square around a ghost, that shows whether it can stand there.
	static Ref<StandardMaterial3D> add_floor(Building *ghost, const Vector2 &size);
	static Ref<StandardMaterial3D> add_mesh(Building *ghost, const Ref<Mesh> &mesh, const Color &color, float height);
	static void show_free(const Ref<StandardMaterial3D> &floor, bool free);
	Vector3 keep_on_map(const Vector3 &place) const;
	/// Whether something is built there without the protection of the border.
	bool is_outside(const Vector3 &place) const { return !town->get_territory().is_empty() && !town->get_territory().has(place); }

	Town *town;
	String kind;
	int level;
};

/// One building. Wall towers go to the ends of walls, and gates into walls.
class BuildingPlacement : public Placement {
public:
	BuildingPlacement(Town *town, const String &kind, int level, Place *moved = nullptr);
	bool is_move() const override { return moved; }
	~BuildingPlacement() override { ghost->queue_free(); }

	void move(const Vector3 &place) override;
	void turn(float angle) override;
	/// Turns the front door towards the mouse.
	void drag(const Vector3 &from, const Vector3 &to) override;
	String find_trouble() const override;
	void build(const std::vector<Person *> &group) override;
	String get_advice() const override;

private:
	void update();
	Dictionary get_cost() const;

	Building *ghost;
	Place *moved;
	Ref<StandardMaterial3D> floor;
	bool free = true;
};

/// A wall, fence or pavement from one point to another, as in 0 A.D.: two clicks, or one drag. It holds on to the ends of other walls.
class WallPlacement : public Placement {
public:
	WallPlacement(Town *town, const String &kind, int level);
	~WallPlacement() override;

	void move(const Vector3 &place) override;
	void drag(const Vector3 &from, const Vector3 &to) override;
	bool click() override;
	String find_trouble() const override;
	void build(const std::vector<Person *> &group) override;
	String get_advice() const override;

private:
	struct Ghost {
		Building *node;
		Ref<StandardMaterial3D> floor;
	};

	Vector3 hold_on(const Vector3 &place) const;
	void update();

	Building *posts[2];
	std::vector<Ghost> ghosts;
	std::vector<WallPiece> pieces;
	Vector3 from, to;
	bool begun = false, free = true;
	bool drawn = false, drawing = false; // begun with a drag, and still at it
};

} // namespace godot
