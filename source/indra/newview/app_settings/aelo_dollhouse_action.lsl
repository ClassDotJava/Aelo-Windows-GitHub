// Aelo Dollhouse actions. Free to use and change in anything you make.
//
// Put this in the root prim of your object. In Aelo's Dollhouse the object then
// shows your own actions, such as "Make coffee". The avatar walks over first.
// It also adds a short [aelo-do:...] note to the object's description, which is
// how the viewer knows the list. Residents without Aelo see nothing new.
//
// EDIT THIS LIST. Up to three actions. For each one:
//   "Name"     up to 32 letters, without ; [ or ]
//   seconds    how long it takes
//   "Item"     something in this object to give when it is done, or ""
//   "Sound"    a sound in this object to play when it starts, or ""
list ACTIONS = [
    "Make coffee", 12.0, "", "",
    "Clean the machine", 8.0, "", ""
];

// How close somebody has to be, in metres.
float REACH = 6.0;

// Your other scripts can join in. Each start and finish is sent to them:
//   link_message(integer sender, integer 7353, string "start;0" or "done;0", key who)

integer CHANNEL = 7353;
integer STRIDE = 4;
key gWho = NULL_KEY;
integer gAction = -1;

say(key who, string text)
{
    llRegionSayTo(who, 0, "[aelo-do]" + text);
}

// Keeps your own description and adds the list at the end.
writeList()
{
    string names;
    integer count = llGetListLength(ACTIONS) / STRIDE;
    if (count > 3) count = 3;
    integer i;
    for (i = 0; i < count; ++i)
    {
        if (i) names += ";";
        names += llList2String(ACTIONS, i * STRIDE);
    }
    string description = llGetObjectDesc();
    integer start = llSubStringIndex(description, "[aelo-do:");
    if (start != -1)
    {
        string rest = llGetSubString(description, start, -1);
        integer end = llSubStringIndex(rest, "]");
        string after;
        if (end != -1 && end < llStringLength(rest) - 1) after = llGetSubString(rest, end + 1, -1);
        if (start > 0) description = llGetSubString(description, 0, start - 1) + after;
        else description = after;
    }
    description = llStringTrim(description, STRING_TRIM);
    string tag = "[aelo-do:" + names + "]";
    integer room = 126 - llStringLength(tag);
    if (room < 0)
    {
        llOwnerSay("The action names are too long together. Please shorten them.");
        return;
    }
    if (description != "" && room > 1) description = llGetSubString(description, 0, room - 2) + " " + tag;
    else description = tag;
    if (description != llGetObjectDesc()) llSetObjectDesc(description);
}

finish()
{
    string item = llList2String(ACTIONS, gAction * STRIDE + 2);
    if (item != "" && llGetInventoryType(item) != INVENTORY_NONE) llGiveInventory(gWho, item);
    llMessageLinked(LINK_SET, CHANNEL, "done;" + (string)gAction, gWho);
    say(gWho, "done");
    gWho = NULL_KEY;
    gAction = -1;
}

default
{
    state_entry()
    {
        writeList();
        llListen(CHANNEL, "", NULL_KEY, "");
    }

    on_rez(integer start)
    {
        llResetScript();
    }

    listen(integer channel, string name, key who, string text)
    {
        // "aelo-do;<this object>;<which action>"
        list parts = llParseStringKeepNulls(text, [";"], []);
        if (llGetListLength(parts) != 3 || llList2String(parts, 0) != "aelo-do") return;
        if (llList2Key(parts, 1) != llGetKey()) return;
        if (llGetAgentSize(who) == ZERO_VECTOR) return; // people only
        integer action = (integer)llList2String(parts, 2);
        if (action < 0 || action >= llGetListLength(ACTIONS) / STRIDE) return;
        if (gWho != NULL_KEY)
        {
            say(who, "no;Somebody is using it");
            return;
        }
        list where = llGetObjectDetails(who, [OBJECT_POS]);
        list box = llGetBoundingBox(llGetKey());
        float size = llVecMag(llList2Vector(box, 1) - llList2Vector(box, 0)) * 0.5;
        if (llVecDist(llGetPos(), llList2Vector(where, 0)) > REACH + size)
        {
            say(who, "no;Come a little closer");
            return;
        }
        gWho = who;
        gAction = action;
        float seconds = llList2Float(ACTIONS, action * STRIDE + 1);
        if (seconds < 0.5) seconds = 0.5;
        string sound = llList2String(ACTIONS, action * STRIDE + 3);
        if (sound != "" && llGetInventoryType(sound) == INVENTORY_SOUND) llPlaySound(sound, 1.0);
        say(who, "started;" + (string)llRound(seconds));
        llMessageLinked(LINK_SET, CHANNEL, "start;" + (string)action, who);
        llSetTimerEvent(seconds);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        if (gWho != NULL_KEY) finish();
    }
}
