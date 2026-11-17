/** Import creator shape XML as a new inventory shape. LGPL-2.1-only. */
#pragma once
#include "llfloater.h"
#include <map>
class LLFloaterAurexaShapeImport final:public LLFloater {
public:
 explicit LLFloaterAurexaShapeImport(const LLSD& key):LLFloater(key){}
 bool postBuild() override;
 void onOpen(const LLSD& key) override;
private:
 void choose();void load(const std::string& path);void create();void status(const std::string& text);
 std::map<S32,F32> mParams;
 LLUUID mAccount,mCreatedItem;
 bool mCreating=false;
 U32 mGeneration=0;
};
