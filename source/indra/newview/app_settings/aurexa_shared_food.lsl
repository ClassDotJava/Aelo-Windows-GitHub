// Aelo Roleplay shared food. Install one running copy in the food's root prim.
integer SETUP_CHANNEL = 271643;
string PROTOCOL = " AeloRPFood/1 ";
string STORAGE = "aelo.rp.shared-food.v1";

string loadFood()
{
    string food = llLinksetDataRead(STORAGE);
    if (llJsonGetValue(food, ["owner"]) != (string)llGetOwner()) return "";
    return food;
}

showFood(string food)
{
    if (food == "")
        llSetText("Set up shared food in the Food Labeler", <1.0, 1.0, 1.0>, 1.0);
    else
    {
        integer left = (integer)llJsonGetValue(food, ["left"]);
        string name = llJsonGetValue(food, ["name"]);
        string hint = "\nTouch to take one";
        if (left == 0) hint = "\nSold out";
        llSetText("Shared RP food\n" + name + "\n" + (string)left + " uses left" + hint,
            <1.0, 1.0, 1.0>, 1.0);
    }
}

reply(key avatar, string note, string payload)
{
    llRegionSayTo(avatar, 0, note + PROTOCOL + payload);
}

notifyEmpty(string food)
{
    string disposal = llJsonGetValue(food, ["disposal"]);
    if (disposal == "keep" || disposal == "trash")
        reply(llGetOwner(), "Shared food is empty.", llList2Json(JSON_OBJECT,
            ["kind", "depleted", "nonce", llJsonGetValue(food, ["nonce"]), "disposal", disposal]));
}

takeServing(key avatar)
{
    string food = loadFood();
    if (food == "") return;
    integer left = (integer)llJsonGetValue(food, ["left"]);
    if (left <= 0)
    {
        llRegionSayTo(avatar, 0, "No uses left for this food.");
        if (avatar == llGetOwner()) notifyEmpty(food);
        return;
    }
    --left;
    food = llJsonSetValue(food, ["left"], (string)left);
    if (llLinksetDataWrite(STORAGE, food) != LINKSETDATA_OK)
    {
        llRegionSayTo(avatar, 0, "Could not save this serving. Try again.");
        return;
    }
    showFood(food);
    string payload = llList2Json(JSON_OBJECT, ["kind", "served", "avatar", (string)avatar,
        "receipt", (string)llGenerateKey()]);
    payload = llJsonSetValue(payload, ["effects"], llJsonGetValue(food, ["effects"]));
    reply(avatar, "Took one serving. " + (string)left + " uses left.", payload);
    if (left == 0) notifyEmpty(food);
}

default
{
    state_entry()
    {
        if (llGetLinkNumber() > 1)
        {
            llOwnerSay("Put Shared RP Food in the root prim.");
            return;
        }
        llListen(SETUP_CHANNEL, "", llGetOwner(), "");
        showFood(loadFood());
    }

    on_rez(integer parameter) { llResetScript(); }

    changed(integer changes)
    {
        if (changes & (CHANGED_OWNER | CHANGED_LINK)) llResetScript();
    }

    listen(integer channel, string name, key id, string message)
    {
        if (channel != SETUP_CHANNEL || id != llGetOwner() || llGetAttached()) return;
        if (llJsonGetValue(message, ["object"]) != (string)llGetKey()) return;
        string nonce = llJsonGetValue(message, ["nonce"]);
        string label = llJsonGetValue(message, ["name"]);
        integer uses = (integer)llJsonGetValue(message, ["uses"]);
        if (llStringLength(nonce) != 36 || label == JSON_INVALID || uses < 1 || uses > 30
            || llJsonValueType(message, ["effects"]) != JSON_ARRAY) return;

        string food = loadFood();
        if (llJsonGetValue(food, ["nonce"]) != nonce)
        {
            food = llJsonSetValue(message, ["owner"], (string)id);
            food = llJsonSetValue(food, ["left"], (string)uses);
            if (llLinksetDataWrite(STORAGE, food) != LINKSETDATA_OK)
            {
                reply(id, "Could not save shared food.", llList2Json(JSON_OBJECT,
                    ["kind", "failed", "nonce", nonce]));
                return;
            }
        }
        showFood(food);
        reply(id, "Shared food is ready.", llList2Json(JSON_OBJECT,
            ["kind", "saved", "nonce", nonce]));
    }

    touch_start(integer total)
    {
        if (llGetLinkNumber() > 1 || llGetAttached()) return;
        integer i;
        for (i = 0; i < total; ++i)
        {
            if ((llDetectedType(i) & AGENT) && llVecDist(llGetRootPosition(), llDetectedPos(i)) <= 4.0)
                takeServing(llDetectedKey(i));
        }
    }
}
