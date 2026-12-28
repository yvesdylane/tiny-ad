// The market, where the player changes one resource for another. It follows the barter of 0 A.D.:
// what is given gets cheaper, what is taken gets dearer, and with time prices go back.
#include "rules/rules.h"
#include "town/town.h"

using namespace godot;

int Town::get_market_level() const {
	int level = 0;
	for (const std::unique_ptr<Place> &place : places) {
		if (place->built && !place->gone && place->node->get_kind() == "market") {
			level = MAX(level, place->node->get_level());
		}
	}
	return level;
}

/// What comes back for one deal at these prices, which it changes. Each resource moves by how much
/// of it changes hands, so going around in circles never makes a profit.
int Town::make_deal(Dictionary &shifts, const String &give, const String &take) const {
	const Dictionary rules = Rules::get("market"), worth = rules["worth"], moves = rules["moves"];
	const Array fees = rules["fee"];
	const double deal = rules["deal"], most = rules["most"], fee = fees[CLAMP(get_market_level(), 1, (int)fees.size()) - 1];
	const double given = shifts.get(give, 0), taken = shifts.get(take, 0);
	const double sells = (double)worth[give] * (100 - fee + given), buys = (double)worth[take] * (100 + fee + taken);
	const int result = Math::floor(deal * sells / buys);
	shifts[give] = MAX(given - (double)moves[give] * deal / 100, -most);
	shifts[take] = MIN(taken + (double)moves[take] * result / 100, most);
	return result;
}

int Town::get_exchange(const String &give, const String &take, int deals) const {
	Dictionary shifts = price_shifts.duplicate();
	int sum = 0;
	for (int i = 0; i < deals; i++) {
		sum += make_deal(shifts, give, take);
	}
	return sum;
}

String Town::find_missing_to_exchange(const String &give, const String &take) const {
	if (get_market_level() == 0) {
		return "Needs a market";
	}
	if (give == take) {
		return "Choose something else to give";
	}
	Dictionary cost;
	cost[give] = Rules::get("market")["deal"];
	if (const String missing = find_missing(cost); !missing.is_empty()) {
		return missing;
	}
	const int result = get_exchange(give, take);
	if (result < 1) {
		return vformat("Nobody wants more %s now", give);
	}
	return (int)stock[take] + result > get_space(take) ? vformat("The stores have no room for more %s", take) : String();
}

void Town::exchange(const String &give, const String &take) {
	if (!find_missing_to_exchange(give, take).is_empty()) {
		return;
	}
	stock[give] = (int)stock[give] - (int)Rules::get("market")["deal"];
	stock[take] = (int)stock[take] + make_deal(price_shifts, give, take);
	changed = true;
}

void Town::recover_prices(double days) {
	const Array speeds = Rules::get("market")["recovers"];
	const double step = days * (double)speeds[CLAMP(get_market_level(), 1, (int)speeds.size()) - 1];
	const Array names = price_shifts.keys();
	for (int i = 0; i < names.size(); i++) {
		const double shift = price_shifts[names[i]];
		if (Math::abs(shift) <= step) {
			price_shifts.erase(names[i]);
		} else {
			price_shifts[names[i]] = shift - SIGN(shift) * step;
		}
	}
}
