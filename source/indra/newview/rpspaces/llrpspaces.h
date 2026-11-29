/** Spaces entry points. Disabled dispatch allocates no feature state. LGPL-2.1-only */
#pragma once
#include "llrpspacesstate.h"
#include "llkeyboard.h"

namespace RPSpaces
{
bool enabled();
bool available();
bool overviewActive();
void registerUI();
void toggle();
void update();
void shutdown(bool capture = true);
void releaseGL();
void updateUI();
bool keyDown(KEY key, MASK mask, bool repeated = false);
Document *document();
Space *current();
LLRect safeArea();
const std::string &message();
void message(const std::string &value);
void refreshWindows();
bool select(const std::string &id);
void cancelSwitch();
bool cancelInteraction();
void runDemo();
void cancelDemo();
void saveCurrent();
void create(const std::string &name);
void duplicate();
void rename(const std::string &name);
void erase();
void reorderSpace(int direction);
void edit(const std::string &name, const std::string &icon, const std::string &color, const std::string &mode,
          bool bindTheme);
void pin(const std::string &instance);
void minimize(const std::string &instance);
void close(const std::string &instance);
void activate(const std::string &instance, const LLRect &card = {});
void membership(const std::string &instance, const std::string &space, bool move, bool shared);
void reorderWindow(const std::string &instance, std::size_t index);
void exportCurrent();
void importFile();
} // namespace RPSpaces
