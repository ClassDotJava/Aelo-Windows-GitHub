// Aelo starter unpacker - MIT license.
// Install in the ROOT prim of a NEW box; keep an existing unpacker script.
// Only the current owner can unpack. The box is never automatically deleted.
integer channel;
integer listener;
float nextTouch;
closePrompt()
{
    if (listener) llListenRemove(listener);
    listener = 0;
    llSetTimerEvent(0.0);
}
unpack()
{
    list copies;
    list singles;
    integer count = llGetInventoryNumber(INVENTORY_ALL);
    integer i;
    for (i = 0; i < count; ++i)
    {
        string name = llGetInventoryName(INVENTORY_ALL, i);
        if (llGetInventoryType(name) != INVENTORY_SCRIPT)
        {
            if (llGetInventoryPermMask(name, MASK_OWNER) & PERM_COPY) copies += [name];
            else singles += [name];
        }
        if (llGetFreeMemory() < 12000)
        {
            llOwnerSay("Too many contents for this starter script. Use smaller packages or your existing unpacker. Nothing sent.");
            return;
        }
    }
    if (llGetListLength(singles) && llGetAttached())
    {
        llOwnerSay("This package contains no-copy items. Rez the unpacker on land where you can build, then touch it. Nothing sent.");
        return;
    }
    if (!(llGetListLength(copies) + llGetListLength(singles)))
    {
        llOwnerSay("No products to unpack. Only standalone scripts remain.");
        return;
    }
    string folder = llGetSubString(llGetObjectName(), 0, 62);
    for (i = 0; i < llGetListLength(copies); i += 32)
        llGiveInventoryList(llGetOwner(), folder, llList2List(copies, i, i + 31));
    // Snapshot names first: no-copy transfers remove contents while giving.
    for (i = 0; i < llGetListLength(singles); ++i)
    {
        string name = llList2String(singles, i);
        if (llGetInventoryType(name) != INVENTORY_NONE) llGiveInventory(llGetOwner(), name);
    }
    llOwnerSay("Offers sent. Accept them and check your inventory. Delivery cannot be confirmed by this script. The unpacker has not been deleted.");
    nextTouch = llGetTime() + 5.0;
}
default
{
    state_entry() { nextTouch = 0.0; }
    on_rez(integer param) { llResetScript(); }
    changed(integer change) { if (change & CHANGED_OWNER) llResetScript(); }
    touch_start(integer count)
    {
        if (llDetectedKey(0) != llGetOwner() || llGetTime() < nextTouch) return;
        closePrompt();
        channel = -1 - (integer)llFrand(1000000000.0);
        listener = llListen(channel, "", llGetOwner(), "");
        llDialog(llGetOwner(), "Unpack your products? Accept the offers. No-copy items leave this box and can be lost if declined. Rez the box first for no-copy items. This never deletes the unpacker.", ["Unpack", "Cancel"], channel);
        llSetTimerEvent(60.0);
    }
    listen(integer ch, string name, key id, string message)
    {
        if (id != llGetOwner() || ch != channel) return;
        closePrompt();
        if (message == "Unpack") unpack();
    }
    timer() { closePrompt(); }
}
