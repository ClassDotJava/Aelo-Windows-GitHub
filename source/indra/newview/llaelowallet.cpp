/** Every L$ that comes in or goes out. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelowallet.h"

#include "llaeloappearance.h"
#include "llaelochatheadspolicy.h" // previewLine
#include "llaeloframepolicy.h"
#include "llaelolinktext.h"
#include "llaelowalletpolicy.h"
#include "llagent.h"
#include "llaurexarlv.h"
#include "llavataractions.h"
#include "lldate.h"
#include "lldir.h"
#include "llfile.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llgroupactions.h"
#include "llmutelist.h"
#include "llsdserialize.h"
#include "llstatusbar.h"
#include "lltransactiontypes.h"
#include "llviewercontrol.h"
#include "message.h"
#include "workqueue.h"

#include <sstream>

namespace
{
using AeloWallet::Entry;

constexpr size_t kept = 300;
AeloWalletPolicy::Ledger ledger;
std::deque<Entry> list;
bool started = false, dirty = false;
F64 nextSave = 0.;

F64 uptime() { return LLFrameTimer::getElapsedSeconds(); }
std::string file() { return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_transactions.xml"); }

void start()
{
    if (started || gAgentID.isNull()) return;
    started = true;
    for (const auto& path : {file(), file() + ".new"})
    {
        llifstream in(path, std::ios::binary);
        LLSD saved;
        if (!in.is_open() || LLSDSerialize::fromXML(saved, in) == LLSDParser::PARSE_FAILURE || !saved.isArray()) continue;
        for (const auto& row : llsd::inArray(saved))
        {
            if (list.size() >= kept) break;
            Entry entry;
            entry.id = row["id"].asUUID();
            entry.who = row["who"].asUUID();
            entry.amount = row["amount"].asInteger();
            entry.type = row["type"].asInteger();
            entry.group = row["group"].asBoolean();
            entry.failed = row["failed"].asBoolean();
            entry.text = row["text"].asString();
            entry.when = row["when"].asReal();
            if (entry.id.notNull() && entry.amount) list.push_back(std::move(entry));
        }
        break;
    }
}

void save()
{
    dirty = false;
    LLSD rows = LLSD::emptyArray();
    for (const auto& entry : list)
        rows.append(LLSD().with("id", entry.id).with("who", entry.who).with("amount", entry.amount).with("type", entry.type)
            .with("group", entry.group).with("failed", entry.failed).with("text", entry.text).with("when", entry.when));
    std::ostringstream text;
    LLSDSerialize::toXML(rows, text);
    const auto write = [path = file(), data = text.str()]
    {
        // Written beside the old one first, so it is never left half done.
        const std::string fresh = path + ".new";
        {
            llofstream out(fresh, std::ios::binary | std::ios::trunc);
            out.write(data.data(), std::streamsize(data.size()));
            out.flush();
            if (!out.good()) return;
        }
        LLFile::remove(path, ENOENT);
        LLFile::rename(fresh, path);
    };
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!worker || !worker->post(write)) write();
}

void add(Entry entry)
{
    entry.when = LLDate::now().secondsSinceEpoch();
    list.push_front(std::move(entry));
    if (list.size() > kept) list.pop_back();
    if (!dirty) nextSave = uptime() + 2.; // a busy tip jar is one save, not fifty
    dirty = true;
}

std::string clean(const std::string& words, size_t limit)
{
    return AeloChatHeads::previewLine(AeloFramePolicy::systemDisplay(words), limit);
}

std::string purpose(const Entry& entry)
{
    const bool in = entry.amount > 0;
    const std::string thing = clean(entry.text, 90);
    switch (entry.type)
    {
        case TRANS_NULL: return "Balance changed";
        case TRANS_GIFT:
            // The shop's own payments carry a long number the shop looks for.
            if (entry.text.size() == 29 && entry.text.compare(0, 5, "AELO-") == 0) return "Decoration Shop";
            // Second Life writes "Payment" when no note was left.
            return thing.empty() || thing == "Payment" ? (in ? "Paid you" : "You paid them") : thing;
        case TRANS_OBJECT_SALE: return (in ? "Sold " : "Bought ") + (thing.empty() ? std::string("an object") : thing);
        case TRANS_PAY_OBJECT: return in ? "Paid your " + (thing.empty() ? std::string("object") : thing) :
            "Paid " + (thing.empty() ? std::string("an object") : thing);
        case TRANS_OBJECT_PAYS: return thing.empty() ? std::string(in ? "From an object" : "Paid by your object") :
            (in ? "From " : "Paid by your ") + thing;
        case TRANS_UPLOAD_CHARGE: return "Upload fee";
        case TRANS_GROUP_CREATE: return "New group";
        case TRANS_GROUP_JOIN: return "Group joining fee";
        case TRANS_CLASSIFIED_CHARGE:
        case TRANS_CLASSIFIED_RENEW: return "Classified ad";
        case TRANS_PARCEL_DIR_FEE: return "Land shown in search";
        case TRANS_LAND_SALE: return in ? "Sold land" : "Bought land";
        case TRANS_LAND_PASS_SALE: return "Land pass";
        case TRANS_GROUP_LAND_DEED: return "Land given to a group";
        case TRANS_REFUND_PURCHASE: return "Refund";
        case TRANS_EVENT_FEE: return "Event fee";
        case TRANS_EVENT_PRIZE: return "Event prize";
        default:
            if (entry.type >= TRANS_STIPEND_BASIC && entry.type <= TRANS_STIPEND_DELTA) return "Stipend";
            return thing.empty() ? "Payment" : thing;
    }
}
}

namespace AeloWallet
{
void heard(LLMessageSystem* msg, S32 balance)
{
    start();
    const F64 now = uptime();
    const bool first = !ledger.known; // the balance at login is not a change
    ledger.balance(balance, now);
    if (!msg->has("TransactionInfo")) return;

    Entry entry;
    LLUUID source, dest;
    bool fromGroup = false, toGroup = false, success = false;
    S32 value = 0;
    msg->getUUID("MoneyData", "TransactionID", entry.id);
    msg->getBOOL("MoneyData", "TransactionSuccess", success);
    msg->getS32("TransactionInfo", "TransactionType", entry.type);
    msg->getUUID("TransactionInfo", "SourceID", source);
    msg->getBOOL("TransactionInfo", "IsSourceGroup", fromGroup);
    msg->getUUID("TransactionInfo", "DestID", dest);
    msg->getBOOL("TransactionInfo", "IsDestGroup", toGroup);
    msg->getS32("TransactionInfo", "Amount", value);
    msg->getString("TransactionInfo", "ItemDescription", entry.text);

    // Only your own pocket. Group money comes past here too, and a plain
    // balance has nobody on either side.
    const bool paid = source == gAgentID && !fromGroup, got = dest == gAgentID && !toGroup;
    if (paid == got || value <= 0) return;
    if (entry.id.isNull()) entry.id.generate();
    else if (find(entry.id)) return; // it says things twice
    entry.amount = paid ? -value : value;
    entry.failed = !success;
    entry.who = paid ? dest : source;
    entry.group = paid ? toGroup : fromGroup;
    if (LLMuteList::getInstance()->isMuted(entry.who)) entry.text.clear();
    if (success && !first) ledger.explained(entry.amount, now);
    add(std::move(entry));
}

void tick()
{
    start();
    const F64 now = uptime();
    if (ledger.ask(now) && gAgent.getRegion()) LLStatusBar::sendMoneyBalanceRequest();
    if (const S64 left = ledger.unexplained(now))
    {
        Entry entry;
        entry.id.generate();
        entry.amount = S32(left);
        add(std::move(entry));
    }
    if (dirty && now >= nextSave) save();
}

const std::deque<Entry>& entries() { start(); return list; }

const Entry* find(const LLUUID& transaction)
{
    if (transaction.isNull()) return nullptr;
    for (const auto& entry : entries())
        if (entry.id == transaction) return &entry;
    return nullptr;
}

S64 change()
{
    static LLCachedControl<bool> hidden(gSavedSettings, "ObscureBalanceInStatusBar", false);
    return hidden ? 0 : ledger.showing(uptime());
}
F32 changeAge() { return F32(uptime() - ledger.changedAt); }
std::string amount(S64 value) { return AeloWalletPolicy::amount(value); }

std::string shown(const std::string& balance)
{
    const S64 now = change();
    return now ? amount(now) : balance;
}

std::string shown(const std::string& balance, const LLFontGL* face, F32 room)
{
    const S64 now = change();
    if (!now) return balance;
    const std::string words = amount(now);
    return F32(face->getWidth(words)) <= room ? words : AeloWalletPolicy::bare(words);
}

LLColor4 tone(S64 value, const LLColor4& ink)
{
    const bool onDark = AeloAppearance::contrast(ink, LLColor4::black) > AeloAppearance::contrast(ink, LLColor4::white);
    if (value > 0) return onDark ? LLColor4(.45f, .91f, .66f, ink.mV[3]) : LLColor4(.03f, .42f, .23f, ink.mV[3]);
    return onDark ? LLColor4(1.f, .60f, .56f, ink.mV[3]) : LLColor4(.67f, .11f, .09f, ink.mV[3]);
}

std::string title(const Entry& entry)
{
    if (entry.who.isNull()) return purpose(entry);
    if (AurexaRLV::blocked("shownames")) return entry.group ? "A group" : "Someone";
    const std::string link = entry.group ? "secondlife:///app/group/" + entry.who.asString() + "/inspect" :
        "secondlife:///app/agent/" + entry.who.asString() + "/displayname";
    return clean(AeloLinkText::readable(link), 60);
}

std::string detail(const Entry& entry)
{
    if (entry.failed) return "Didn't go through";
    if (entry.type == TRANS_NULL) return "Second Life gave no reason";
    return entry.who.isNull() ? "Second Life" : purpose(entry);
}

std::string ago(F64 when)
{
    const F64 age = llmax(0., LLDate::now().secondsSinceEpoch() - when);
    if (age < 60.) return "Just now";
    if (age < 3600.) return llformat("%d min ago", S32(age / 60.));
    if (age < 86400.) return llformat("%d h ago", S32(age / 3600.));
    const S32 days = S32(age / 86400.);
    return llformat(days == 1 ? "%d day ago" : "%d days ago", days);
}

void open(const Entry& entry)
{
    if (entry.who.isNull() || AurexaRLV::blocked("shownames")) return;
    if (entry.group) LLGroupActions::show(entry.who);
    else LLAvatarActions::showProfile(entry.who);
}
}
