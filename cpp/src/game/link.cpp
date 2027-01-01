#include "game/link.h"
#include "rules/rules.h"
#include "town/orders.h"

#include <godot_cpp/classes/e_net_connection.hpp>
#include <godot_cpp/classes/e_net_packet_peer.hpp>
#include <godot_cpp/classes/ip.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>

using namespace godot;

namespace {

const int VERSION = 1; // to be raised when the same orders no longer give the same battle
const int PORT = 20617, RADIO_PORT = 20618;
const double STEP = 1 / 60.0; // seconds
const int STEPS = 6, LATER = 2; // of a turn, and turns until an order is carried out
const int MOST_BYTES = 200000, MOST_ORDERS = 400; // of one message
const int MOST_AT_ONCE = 12; // steps in one frame, for a computer that fell behind
const double JOIN_SECONDS = 8, SILENT_SECONDS = 4;

/// Different for two versions of the game that do not play alike.
int64_t get_version() {
	static const int64_t version = (int64_t)Rules::data().hash() * 1000 + VERSION;
	return version;
}

/// Whether someone may begin a battle with this. Both the start and the map must be for two towns.
bool is_battle(const Variant &start, const Variant &choice) {
	if (start.get_type() != Variant::STRING || choice.get_type() != Variant::DICTIONARY || !Array(Rules::data()["start_order"]).has(start)) {
		return false;
	}
	const Dictionary about = choice;
	const Variant wealth = about.get("wealth", Variant()), seed = about.get("seed", Variant());
	const Array wealths = Rules::data()["wealths"];
	bool known = false;
	for (int i = 0; i < wealths.size(); i++) {
		known = known || Array(wealths[i])[1] == wealth;
	}
	return about.size() == 3 && known && wealth.get_type() == Variant::INT && seed.get_type() == Variant::INT && Array(Rules::data()["battle_order"]).has(about.get("map", Variant()));
}

/// The value in some bytes from outside, or an empty list.
Array decode(const PackedByteArray &bytes) {
	if (bytes.is_empty() || bytes.size() > MOST_BYTES) {
		return Array();
	}
	const Variant value = UtilityFunctions::bytes_to_var(bytes); // never makes objects
	return value.get_type() == Variant::ARRAY ? (Array)value : Array();
}

/// How likely a friend reaches this computer there: 0 when never. Programs also make networks inside the computer.
int judge_address(const String &address) {
	if (address.split(".").size() != 4 || address.begins_with("127.")) {
		return 0;
	}
	const bool inside = address.begins_with("172.17.") || address.begins_with("192.168.122.") || address.begins_with("169.254.");
	return inside ? 1 : address.begins_with("192.168.") ? 4 : address.begins_with("10.") ? 3 : 2;
}

} // namespace

Link::Link() {
	radio.instantiate();
	radio->bind(RADIO_PORT); // when that fails, the friend's address still works
}

Link::~Link() {
	leave();
	radio->close();
}

String Link::get_own_address() {
	String best;
	for (const String &address : IP::get_singleton()->get_local_addresses()) {
		if (judge_address(address) > judge_address(best)) {
			best = address;
		}
	}
	return best;
}

void Link::host(const String &start, const Dictionary &battle) {
	leave();
	start_name = start;
	choice = battle.duplicate();
	peer.instantiate();
	if (peer->create_server(PORT, 1) != OK) {
		end("Can't open a game. Is the game open twice on this computer?");
		return;
	}
	radio->close();
	radio.instantiate();
	radio->set_broadcast_enabled(true);
	hosts = true;
	state = HOSTING;
	age = 10; // the first announcement goes out at once
}

void Link::join(const String &address) {
	leave();
	if (!address.is_valid_ip_address()) {
		end("That is not an address. It looks like 192.168.1.5");
		return;
	}
	peer.instantiate();
	if (peer->create_client(address, PORT) != OK) {
		end("Can't reach " + address);
		return;
	}
	state = JOINING;
}

void Link::leave() {
	if (town) {
		town->on_order = nullptr;
		town = nullptr;
	}
	if (peer.is_valid()) {
		peer->close();
		peer.unref();
	}
	if (hosts) { // listens again
		radio->close();
		radio.instantiate();
		radio->bind(RADIO_PORT);
	}
	theirs.clear();
	next = LATER;
	hosts = false;
	state = ALONE;
	age = 0;
	trouble = String();
}

void Link::end(const String &why) {
	leave();
	trouble = why;
	is_changed = true;
}

/// What came is not from this game. An open game stays open for the friend who is still to come.
void Link::refuse() {
	if (state != HOSTING) {
		end("The other computer sent something that is not from this game");
		return;
	}
	const TypedArray<ENetPacketPeer> all = peer->get_host()->get_peers();
	for (int i = 0; i < all.size(); i++) {
		Object::cast_to<ENetPacketPeer>(all[i])->peer_disconnect();
	}
}

void Link::send(const Array &message) {
	peer->set_target_peer(MultiplayerPeer::TARGET_PEER_BROADCAST); // there is only one
	peer->set_transfer_mode(MultiplayerPeer::TRANSFER_MODE_RELIABLE);
	peer->put_packet(UtilityFunctions::var_to_bytes(message));
}

void Link::start() {
	if (state == MET && hosts) {
		choice["seed"] = (int64_t)(UtilityFunctions::randi() % 1000000000);
		send(Array::make("start", start_name, choice));
		state = PLAYING;
		is_changed = true;
	}
}

bool Link::poll(double delta) {
	is_changed = false;
	if (state == ALONE || state == JOINING) {
		look_for_games(delta);
	}
	if (state == HOSTING) {
		announce(delta);
	}
	if (peer.is_null()) {
		return is_changed;
	}
	peer->poll();
	const MultiplayerPeer::ConnectionStatus status = peer->get_connection_status();
	if (status == MultiplayerPeer::CONNECTION_CONNECTED) {
		// A client says hello first. Until then the server only knows that someone is there.
		if (state == JOINING && age >= 0) {
			send(Array::make("hello", get_version()));
			age = -1; // said
		}
		while (peer.is_valid() && peer->get_available_packet_count() > 0) {
			const PackedByteArray bytes = peer->get_packet();
			read(decode(bytes));
		}
	}
	if (peer.is_null()) {
		return is_changed;
	}
	if (state == JOINING && ((age >= 0 && (age += delta) > JOIN_SECONDS) || status == MultiplayerPeer::CONNECTION_DISCONNECTED)) {
		end("Nobody answers there. Is the game open on the other computer, and on the same Wi-Fi?");
	} else if (state == MET || state == PLAYING) {
		const bool gone = hosts ? peer->get_host().is_null() || peer->get_host()->get_peers().is_empty() : status != MultiplayerPeer::CONNECTION_CONNECTED;
		// In a battle what has come already is still played.
		if (gone && !(state == PLAYING && town && theirs.count(turn))) {
			if (hosts && state == MET) {
				state = HOSTING;
				is_changed = true;
			} else {
				end("Your friend has left");
			}
		}
	}
	return is_changed;
}

/// Everything that can come from the other computer. Anything else ends the connection.
void Link::read(const Array &message) {
	const String what = message.is_empty() || message[0].get_type() != Variant::STRING ? String() : (String)message[0];
	if (what == "hello") {
		read_hello(message);
	} else if (what == "start" && state == MET && !hosts && message.size() == 3 && is_battle(message[1], message[2])) {
		start_name = message[1];
		choice = message[2];
		state = PLAYING;
		is_changed = true;
	} else if (what == "turn" && state == PLAYING) {
		read_turn(message);
	} else {
		refuse();
	}
}

/// The client says its version, and the host answers with its own and with the battle that it has chosen.
void Link::read_hello(const Array &message) {
	const bool fits = message.size() >= 2 && message[1].get_type() == Variant::INT && (int64_t)message[1] == get_version();
	if (hosts && state == HOSTING) {
		Dictionary shown = choice.duplicate();
		shown["seed"] = 0;
		send(Array::make("hello", get_version(), start_name, shown));
		if (fits) {
			state = MET;
			trouble = String();
		} else {
			trouble = "Someone with another version of the game tried to join";
		}
		is_changed = true;
	} else if (!hosts && state == JOINING) {
		if (!fits) {
			end("Your friend has another version of the game. Both need the same one");
		} else if (message.size() != 4 || !is_battle(message[2], message[3])) {
			refuse();
		} else {
			start_name = message[2];
			choice = message[3];
			state = MET;
			is_changed = true;
		}
	}
}

void Link::read_turn(const Array &message) {
	const bool right = message.size() == 4 && message[1].get_type() == Variant::INT && message[2].get_type() == Variant::INT && message[3].get_type() == Variant::ARRAY;
	const int number = right ? (int)message[1] : -1;
	const Array orders = right ? (Array)message[3] : Array();
	if (!right || number != next || orders.size() > MOST_ORDERS) {
		refuse();
		return;
	}
	theirs[number] = { orders, message[2] };
	next++;
}

void Link::play(Town *value) {
	town = value;
	turn = step = 0;
	time = waiting = 0;
	given = Array();
	mine.clear();
	sums.clear();
	town->on_order = [this](const Array &order) {
		if (given.size() < MOST_ORDERS) {
			given.push_back(order);
		}
	};
}

/// Carries out the orders of this turn and sends those for a later one. Returns false when the friend's are not there yet.
bool Link::begin_turn() {
	if (turn >= LATER && !theirs.count(turn)) {
		return false;
	}
	const int64_t sum = town->measure_state();
	sums[turn] = sum;
	if (turn >= LATER) {
		const Turn &other = theirs[turn];
		if (other.sum != sums[turn - LATER]) {
			end("The two computers no longer have the same battle, so it can't go on");
			return false;
		}
		const std::vector<Town *> &towns = town->ground->towns;
		for (size_t side = 0; side < towns.size(); side++) { // the host's orders first, on both computers
			const Array orders = towns[side] == town ? mine[turn].orders : other.orders;
			for (int i = 0; i < orders.size(); i++) {
				if (orders[i].get_type() != Variant::ARRAY || !orders::carry_out(towns[side], orders[i])) {
					WARN_PRINT("An order that makes no sense was left out.");
				}
			}
		}
		mine.erase(turn);
		theirs.erase(turn);
		sums.erase(turn - LATER);
	}
	mine[turn + LATER] = { given, sum };
	send(Array::make("turn", turn + LATER, sum, given));
	given = Array();
	return true;
}

bool Link::advance(double delta) {
	bool changed = false;
	time = MIN(time + delta, STEP * MOST_AT_ONCE);
	while (town && time >= STEP) {
		if (step == 0) {
			const bool ordered = turn >= LATER && theirs.count(turn) && (!mine[turn].orders.is_empty() || !theirs[turn].orders.is_empty());
			if (!begin_turn()) {
				waiting += delta;
				time = 0;
				break;
			}
			waiting = 0;
			changed = changed || ordered;
		}
		changed = town->ground->towns[0]->advance(STEP) || changed;
		time -= STEP;
		if (++step == STEPS) {
			step = 0;
			turn++;
		}
	}
	return changed;
}

/// Tells everyone on the same network about the open game. Only what the battle is, nothing about the player.
void Link::announce(double delta) {
	if ((age += delta) < 1) {
		return;
	}
	age = 0;
	const PackedByteArray bytes = UtilityFunctions::var_to_bytes(Array::make("tiny-ad", get_version(), start_name, choice["map"], choice["wealth"]));
	PackedStringArray goals = { "255.255.255.255" };
	if (get_own_address().is_empty()) {
		goals.push_back("127.0.0.1"); // without a network only another copy on this computer hears it
	}
	for (const String &address : IP::get_singleton()->get_local_addresses()) {
		if (judge_address(address) > 0) { // not every computer sends the first one to all its networks
			goals.push_back(address.substr(0, address.rfind(".")) + ".255");
		}
	}
	for (const String &goal : goals) {
		if (radio->set_dest_address(goal, RADIO_PORT) == OK) {
			radio->put_packet(bytes);
		}
	}
}

void Link::look_for_games(double delta) {
	for (Found &one : found) {
		one.age += delta;
	}
	const size_t before = found.size();
	found.erase(std::remove_if(found.begin(), found.end(), [](const Found &one) { return one.age > SILENT_SECONDS; }), found.end());
	is_changed = is_changed || found.size() != before;
	for (int i = 0; i < 20 && radio->is_bound() && radio->get_available_packet_count() > 0; i++) {
		const PackedByteArray bytes = radio->get_packet();
		const String address = radio->get_packet_ip();
		const Array about = bytes.size() > 500 ? Array() : decode(bytes);
		if (about.size() != 5 || about[0] != Variant("tiny-ad") || about[1].get_type() != Variant::INT || about[2].get_type() != Variant::STRING || about[3].get_type() != Variant::STRING || about[4].get_type() != Variant::INT) {
			continue;
		}
		Found one = { address, about[2], about[3], about[4], (int64_t)about[1] == get_version() };
		Dictionary battle;
		battle["map"] = one.map;
		battle["wealth"] = one.wealth;
		battle["seed"] = 0;
		if (one.fits && !is_battle(one.start, battle)) {
			continue;
		}
		const auto here = std::find_if(found.begin(), found.end(), [&](const Found &other) { return other.address == address; });
		if (here == found.end()) {
			if (found.size() < 8) {
				found.push_back(one);
				is_changed = true;
			}
		} else {
			is_changed = is_changed || here->start != one.start || here->map != one.map || here->wealth != one.wealth;
			*here = one;
		}
	}
}
