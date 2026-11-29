/** Life-sim Roleplay: what home objects are and what they do. Pure C++. LGPL-2.1-only. */
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Each kind of home object has a name tag, a room and up to three actions.
// Kinds map onto the Roleplay roles already stored in a resident's data
// ("Bed", "Fridge/Kitchen", ...), so existing assignments keep working: an
// entry without a "kind" is read as the kind for its role.
namespace AeloRPLabels
{
// Same order as AurexaRPStats::Need. Sanity is shown to residents as Fun.
enum Need { Health, Food, Hygiene, Fun, Drink, Energy, NeedCount };
inline constexpr std::array<const char*, NeedCount> needTitles{{"Health", "Food", "Hygiene", "Fun", "Drink", "Energy"}};
// The order needs are listed in on the HUD.
inline constexpr std::array<Need, NeedCount> shownOrder{{Food, Drink, Energy, Hygiene, Fun, Health}};

struct Action
{
    const char* id = "";     // "use" restores the entry's own effects; "outfit" and "screen" open windows
    const char* verb = "";   // button and queue text: "Have a snack"
    const char* doing = "";  // while it runs: "Having a snack"
    const char* gain = "";   // short hint beside the button: "+ Food"
    std::array<double, NeedCount> restores{}; // points restored when it finishes
    double seconds = 0;
};

struct Kind
{
    const char* key;     // saved as "kind" on the entry
    const char* role;    // Roleplay role key in aurexa_roleplay.json "objects"
    const char* title;   // tile label
    const char* unlocks; // one plain sentence shown before saving
    const char* action;  // the first action's verb
    const char* room;    // "Kitchen", shown as "Home · Kitchen"
    const char* helps;   // needs it helps, for the home list
    std::array<Action, 3> actions;
    std::size_t actionCount;
};

namespace detail
{
constexpr std::array<double, NeedCount> gives(double health, double food, double hygiene, double fun,
    double drink, double energy)
{
    return {{health, food, hygiene, fun, drink, energy}};
}
}

inline constexpr std::array<Kind, 12> kinds{{
    {"bed", "Bed", "Bed", "A bed lets you Sleep and Nap. It restores Energy.", "Sleep", "Bedroom", "Energy",
        {{{"sleep", "Sleep", "Sleeping", "++ Energy", detail::gives(8, 0, 0, 5, 0, 70), 90},
          {"nap", "Take a nap", "Napping", "+ Energy", detail::gives(2, 0, 0, 0, 0, 25), 30}}}, 2},
    {"sofa", "Other", "Sofa", "A sofa lets you Relax and Nap. It restores Fun and a little Energy.", "Relax",
        "Living room", "Fun, Energy",
        {{{"relax", "Relax", "Relaxing", "+ Fun", detail::gives(0, 0, 0, 22, 0, 4), 20},
          {"nap", "Take a nap", "Napping", "+ Energy", detail::gives(1, 0, 0, 0, 0, 18), 25}}}, 2},
    {"fridge", "Fridge/Kitchen", "Fridge", "A fridge lets you have a snack, cook a meal or get a drink.",
        "Have a snack", "Kitchen", "Food, Drink",
        {{{"snack", "Have a snack", "Having a snack", "+ Food", detail::gives(0, 22, 0, 2, 0, 0), 15},
          {"cook", "Cook a meal", "Cooking a meal", "++ Food", detail::gives(2, 55, 0, 6, 0, 0), 45},
          {"drink", "Get a drink", "Getting a drink", "+ Drink", detail::gives(0, 0, 0, 0, 30, 0), 8}}}, 3},
    {"stove", "Fridge/Kitchen", "Stove", "A stove lets you Cook. A cooked meal fills Food.", "Cook a meal",
        "Kitchen", "Food",
        {{{"cook", "Cook a meal", "Cooking a meal", "++ Food", detail::gives(2, 55, 0, 6, 0, 0), 45},
          {"bite", "Make a quick bite", "Making a quick bite", "+ Food", detail::gives(0, 25, 0, 0, 0, 0), 20}}}, 2},
    {"shower", "Shower", "Shower", "A shower lets you wash. It restores Hygiene.", "Take a shower", "Bathroom",
        "Hygiene",
        {{{"shower", "Take a shower", "Showering", "++ Hygiene", detail::gives(0, 0, 70, 3, 0, 0), 25}}}, 1},
    {"bath", "Toilet/Bath", "Bath", "A bath restores Hygiene and helps you unwind.", "Take a bath", "Bathroom",
        "Hygiene, Fun",
        {{{"bath", "Take a bath", "Taking a bath", "++ Hygiene", detail::gives(0, 0, 70, 10, 0, 0), 45},
          {"toilet", "Use the toilet", "Using the toilet", "+ Hygiene", detail::gives(0, 0, 15, 0, 0, 0), 8}}}, 2},
    {"sink", "Toilet/Bath", "Sink", "A sink lets you wash up and get a glass of water.", "Wash up", "Bathroom",
        "Hygiene, Drink",
        {{{"wash", "Wash up", "Washing up", "+ Hygiene", detail::gives(0, 0, 15, 0, 0, 0), 8},
          {"water", "Drink water", "Drinking water", "+ Drink", detail::gives(0, 0, 0, 0, 22, 0), 6}}}, 2},
    {"wardrobe", "Wardrobe", "Wardrobe", "A wardrobe is where you change clothes.", "Change clothes", "Bedroom",
        "Outfits",
        {{{"outfit", "Change clothes", "Changing clothes", "Outfits", {}, 0}}}, 1},
    {"tv", "TV", "TV", "A TV lets you Watch TV. It restores Fun.", "Watch TV", "Living room", "Fun",
        {{{"watch", "Watch TV", "Watching TV", "+ Fun", detail::gives(0, 0, 0, 25, 0, 0), 30},
          {"screen", "Watch together", "Watching together", "Media", {}, 0}}}, 2},
    {"table", "Other", "Table", "A table is where you eat. A meal at the table fills Food.", "Eat a meal",
        "Dining room", "Food",
        {{{"eat", "Eat a meal", "Eating", "+ Food", detail::gives(1, 35, 0, 5, 0, 0), 30}}}, 1},
    {"bookshelf", "Other", "Bookshelf", "A bookshelf lets you Read. It restores Fun.", "Read a book",
        "Living room", "Fun",
        {{{"read", "Read a book", "Reading", "+ Fun", detail::gives(0, 0, 0, 20, 0, 0), 25}}}, 1},
    {"other", "Other", "Something else", "It gets a name tag. Choose what it does in Roleplay settings.", "Use",
        "", "Its own effects",
        {{{"use", "Use", "Using", "", {}, 0}}}, 1},
}};

inline constexpr std::size_t otherKind = kinds.size() - 1;

inline const Kind& byKey(std::string_view key)
{
    for (const auto& kind : kinds)
        if (key == kind.key) return kind;
    return kinds[otherKind];
}

// The kind an older entry gets from its role alone.
inline const Kind& find(std::string_view role)
{
    if (role == "Bed") return byKey("bed");
    if (role == "Shower") return byKey("shower");
    if (role == "Toilet/Bath") return byKey("bath");
    if (role == "TV") return byKey("tv");
    if (role == "Fridge/Kitchen") return byKey("fridge");
    if (role == "Wardrobe") return byKey("wardrobe");
    return kinds[otherKind];
}

// An entry's kind: its saved key when that still matches its role, otherwise
// the kind for its role.
inline const Kind& kindOf(std::string_view key, std::string_view role)
{
    const auto& saved = byKey(key);
    if (!key.empty() && saved.role == role) return saved;
    return find(role);
}

inline std::size_t indexOf(const Kind& kind) { return std::size_t(&kind - kinds.data()); }

// A best guess from the object's own name, so most labels are one click.
// Whole-word matching keeps "tv" from matching inside "curtvalance".
inline const Kind& guess(std::string_view objectName)
{
    std::string name(objectName);
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char c) { return char(std::isalnum(c) ? std::tolower(c) : ' '); });
    name = " " + name + " ";
    const auto has = [&](std::initializer_list<const char*> words)
    {
        for (const auto* word : words)
            if (name.find(" " + std::string(word)) != std::string::npos) return true;
        return false;
    };
    const auto exact = [&](std::initializer_list<const char*> words)
    {
        for (const auto* word : words)
            if (name.find(" " + std::string(word) + " ") != std::string::npos) return true;
        return false;
    };
    if (has({"shower"})) return byKey("shower");
    if (has({"sink", "washbasin", "basin", "vanity"})) return byKey("sink");
    if (has({"bath", "toilet", "jacuzzi"}) || exact({"tub", "wc"})) return byKey("bath");
    if (has({"wardrobe", "closet", "dresser", "armoire"})) return byKey("wardrobe");
    if (has({"stove", "oven", "cooker", "hob", "range", "grill"})) return byKey("stove");
    if (has({"fridge", "refrigerator", "kitchen", "microwave", "counter", "pantry"})) return byKey("fridge");
    if (has({"bookshelf", "bookcase", "books", "library"})) return byKey("bookshelf");
    if (has({"sofa", "couch", "loveseat", "sectional", "armchair", "recliner", "settee"})) return byKey("sofa");
    if (has({"television", "console", "arcade", "piano", "guitar"}) || exact({"tv", "telly", "screen", "pc", "computer"}))
        return byKey("tv");
    // "bedside table" and "bedroom lamp" are not beds.
    if (has({"mattress", "futon", "hammock", "bunk"}) || exact({"bed", "cot"})) return byKey("bed");
    if (exact({"table", "desk"}) || has({"dining"})) return byKey("table");
    return kinds[otherKind];
}

// A need in plain words, as the HUD shows it.
inline const char* word(double value)
{
    if (!(value >= 10)) return "Very low";
    if (value < 35) return "Low";
    if (value < 65) return "Okay";
    if (value < 88) return "Good";
    return "Great";
}

inline bool low(double value) { return !(value >= 35); }

// One plain sentence about how the character feels and what fixes it.
// `shown` says which needs this resident tracks.
inline std::string mood(const std::array<double, NeedCount>& values, const std::array<bool, NeedCount>& shown)
{
    static constexpr std::array<const char*, NeedCount> feelings{{
        "Feeling unwell \xC2\xB7 rest and a meal will help", "Feeling hungry \xC2\xB7 eating will fix it",
        "Feeling grubby \xC2\xB7 a shower will fix it", "Feeling bored \xC2\xB7 some fun will fix it",
        "Feeling thirsty \xC2\xB7 a drink will fix it", "Feeling tired \xC2\xB7 sleep will fix it"}};
    int worst = -1;
    for (int need = 0; need < NeedCount; ++need)
        if (shown[size_t(need)] && low(values[size_t(need)]) &&
            (worst < 0 || values[size_t(need)] < values[size_t(worst)])) worst = need;
    if (worst >= 0) return feelings[size_t(worst)];
    for (int need = 0; need < NeedCount; ++need)
        if (shown[size_t(need)] && values[size_t(need)] < 65) return "Doing fine";
    return "Feeling great";
}

// What a home still needs for a full day, from the kinds labelled in it.
inline std::string missing(const std::vector<std::string>& labelledKinds)
{
    const auto have = [&](std::initializer_list<const char*> keys)
    {
        for (const auto* key : keys)
            if (std::find(labelledKinds.begin(), labelledKinds.end(), key) != labelledKinds.end()) return true;
        return false;
    };
    std::string out;
    const auto add = [&](const char* text) { out += out.empty() ? text : std::string(", ") + text; };
    if (!have({"bed"})) add("a Bed");
    if (!have({"fridge", "stove"})) add("a Fridge or Stove");
    if (!have({"shower", "bath"})) add("a Shower or Bath");
    return out.empty() ? std::string("This home has everything for a full day.")
                       : "Still missing for a full day: " + out + ".";
}

// "+22 Food, +2 Fun" for what an action or a food gives.
inline std::string gains(const std::array<double, NeedCount>& restores)
{
    std::string out;
    for (const auto need : shownOrder)
    {
        const double amount = restores[size_t(need)];
        if (amount < .5 && amount > -.5) continue;
        const int whole = int(amount + (amount < 0 ? -.5 : .5));
        out += (out.empty() ? "" : ", ") + std::string(whole > 0 ? "+" : "") + std::to_string(whole) + " " +
            needTitles[size_t(need)];
    }
    return out;
}

// Kinds of food a resident can label. Amounts follow the Roleplay food
// library's fields: "food" fills Food (or Drink when "drink" is set),
// "secondary" fills the other one.
struct FoodKind
{
    const char* key;
    const char* title;
    const char* category; // library category: snacks, meals, drinks, desserts, alcohol
    bool drink;
    double food, secondary, health, fun, energy;
    const char* sentence;
};

inline constexpr std::array<FoodKind, 6> foods{{
    {"snack", "Snack", "snacks", false, 20, 0, 0, 2, 0, "A snack gives +20 Food."},
    {"meal", "Meal", "meals", false, 45, 5, 2, 4, 0, "A meal gives +45 Food and a little Drink."},
    {"drink", "Drink", "drinks", true, 30, 0, 0, 0, 0, "A drink gives +30 Drink."},
    {"dessert", "Dessert", "desserts", false, 15, 0, 0, 8, 0, "A dessert gives +15 Food and +8 Fun."},
    {"coffee", "Coffee or tea", "drinks", true, 15, 0, 0, 2, 12, "Coffee or tea gives +15 Drink and +12 Energy."},
    {"party", "Party drink", "alcohol", true, 10, 0, -2, 10, 0, "A party drink gives +10 Drink and +10 Fun."},
}};

// What a food restores, in need order, for the "+20 Food" hints.
inline std::array<double, NeedCount> foodGains(const FoodKind& kind)
{
    std::array<double, NeedCount> out{};
    out[size_t(kind.drink ? Drink : Food)] = kind.food;
    out[size_t(kind.drink ? Food : Drink)] += kind.secondary;
    out[Health] = kind.health;
    out[Fun] = kind.fun;
    out[Energy] = kind.energy;
    return out;
}

inline const FoodKind& foodByKey(std::string_view key)
{
    for (const auto& kind : foods)
        if (key == kind.key) return kind;
    return foods[0];
}

// The kind a saved food reads as, from its category and whether it is a drink.
inline const FoodKind& foodKindOf(std::string_view category, bool drink, double energy)
{
    if (category == "alcohol") return foodByKey("party");
    if (category == "desserts") return foodByKey("dessert");
    if (drink) return energy > 0 ? foodByKey("coffee") : foodByKey("drink");
    if (category == "snacks") return foodByKey("snack");
    return foodByKey("meal");
}

// A best guess from the item's name, so most food labels are one click.
inline const FoodKind& guessFood(std::string_view itemName)
{
    std::string name(itemName);
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char c) { return char(std::isalnum(c) ? std::tolower(c) : ' '); });
    name = " " + name + " ";
    const auto has = [&](std::initializer_list<const char*> words)
    {
        for (const auto* word : words)
            if (name.find(" " + std::string(word)) != std::string::npos) return true;
        return false;
    };
    if (has({"beer", "wine", "cocktail", "vodka", "whisk", "champagne", "margarita", "mojito", "sake"}))
        return foodByKey("party");
    if (has({"coffee", "latte", "espresso", "cappuccino", "tea", "matcha", "energy drink"})) return foodByKey("coffee");
    if (has({"cake", "cupcake", "donut", "doughnut", "ice cream", "icecream", "pie", "dessert", "chocolate",
             "brownie", "sundae", "macaron"}))
        return foodByKey("dessert");
    if (has({"water", "juice", "soda", "cola", "milk", "smoothie", "lemonade", "drink", "bottle", "cup", "can "}))
        return foodByKey("drink");
    if (has({"pizza", "burger", "sushi", "pasta", "soup", "sandwich", "meal", "plate", "noodle", "ramen", "rice",
             "steak", "taco", "burrito", "salad", "dinner", "lunch", "breakfast", "curry"}))
        return foodByKey("meal");
    return foodByKey("snack");
}

// "0:42" for the time left on an action.
inline std::string clock(double seconds)
{
    const int total = seconds > 0 && seconds < 36000 ? int(seconds + .999) : 0;
    const int minutes = total / 60, rest = total % 60;
    return std::to_string(minutes) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}
}
