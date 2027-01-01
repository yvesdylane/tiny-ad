#pragma once

#include "town/town.h"

#include <godot_cpp/classes/e_net_multiplayer_peer.hpp>
#include <godot_cpp/classes/packet_peer_udp.hpp>

#include <deque>
#include <map>

namespace godot {

/// The connection to a friend on the same network.
///
/// Both computers play the whole battle and only send each other the orders, as in 0 A.D. Time is cut into turns of a
/// tenth of a second. An order is carried out a few turns after it was given, by both in the same turn, and a turn
/// begins only when the orders of both for it are there. So both see the same battle, as long as they have the same
/// version of the game: with every turn they compare a number that is made from the whole battle.
///
/// What comes from the other computer is never trusted: every message and every order is checked.
class Link {
public:
	/// A game that someone on this network has opened.
	struct Found {
		String address, start, map;
		int wealth = 0;
		bool fits = true; // the same version of the game
		double age = 0; // seconds since it was last heard of
	};
	enum State { ALONE, HOSTING, JOINING, MET, PLAYING };

	Link();
	~Link();

	/// Opens a game for a friend, with the start and the choice for Town::begin().
	void host(const String &start, const Dictionary &choice);
	void join(const String &address);
	void leave();
	/// The host begins, as soon as the friend is there.
	void start();

	State get_state() const { return state; }
	bool is_host() const { return hosts; }
	/// Why there is no connection any more, in words for the player.
	const String &get_trouble() const { return trouble; }
	const std::vector<Found> &get_found() const { return found; }
	/// Of this computer on its own network, such as "192.168.1.5". Empty when it has none.
	static String get_own_address();

	/// Reads what has come. To be called every frame, with the seconds since the last one.
	/// Returns whether something changed that a menu shows.
	bool poll(double delta);

	// The battle
	const String &get_start() const { return start_name; }
	const Dictionary &get_choice() const { return choice; }
	/// The player's own town, which gives its orders through this link from now on.
	void play(Town *town);
	/// Lets the battle go on, as far as the friend's orders are there. Returns whether something changed in the town.
	bool advance(double delta);
	/// Seconds since the battle stands still because nothing comes from the friend.
	double get_waiting() const { return waiting; }

private:
	struct Turn {
		Array orders;
		int64_t sum = 0;
	};

	void send(const Array &message);
	void read(const Array &message);
	void read_hello(const Array &message);
	void read_turn(const Array &message);
	void end(const String &why);
	void refuse();
	void look_for_games(double delta);
	void announce(double delta);
	bool begin_turn();

	Ref<ENetMultiplayerPeer> peer;
	Ref<PacketPeerUDP> radio; // tells everyone on the network of this game, or listens for others
	State state = ALONE;
	bool hosts = false, is_changed = false;
	double age = 0; // seconds since the last announcement, or since it began to join
	String trouble, start_name;
	Dictionary choice;
	std::vector<Found> found;

	Town *town = nullptr;
	int turn = 0, step = 0; // of this turn
	int next = 0; // the turn whose orders the friend sends next
	double time = 0, waiting = 0;
	Array given; // orders that are not sent yet
	std::map<int, Turn> mine, theirs;
	std::map<int, int64_t> sums; // of this computer, by turn
};

} // namespace godot
