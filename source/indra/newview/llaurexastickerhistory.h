/** Bounded history for a whole profile edit, including grouped transforms. */
#pragma once
#include <vector>
template<class T> class AurexaStickerHistory {
 std::vector<T> before,after;
public:
 void clear(){before.clear();after.clear();}
 void remember(const T& value){if(before.size()>=64)before.erase(before.begin());before.push_back(value);after.clear();}
 bool undo(T& value){if(before.empty())return false;after.push_back(value);value=before.back();before.pop_back();return true;}
 bool redo(T& value){if(after.empty())return false;before.push_back(value);value=after.back();after.pop_back();return true;}
};
