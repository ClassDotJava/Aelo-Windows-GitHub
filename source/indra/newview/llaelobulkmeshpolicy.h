/** Batch upload state transitions, independent of UI/network. LGPL-2.1-only. */
#pragma once
#include <cmath>
#include <cstdint>
namespace AeloBulkMeshPolicy {
enum class State {Pending,Preparing,Ready,Uploading,Done,Failed,Uncertain,Cancelled};
inline bool fresh(double quoted,double now){return std::isfinite(now)&&std::isfinite(quoted)&&now>=quoted&&now-quoted<300.;}
inline bool retryable(State state){return state==State::Failed||state==State::Cancelled;}
inline bool addPrice(std::int64_t& total,std::int64_t price){if(price<0||price>1000000||total<0||total>1000000-price)return false;total+=price;return true;}
inline bool canSend(State state,bool same_session,bool unchanged,bool quoted,bool consent,bool in_flight){return state==State::Ready&&same_session&&unchanged&&quoted&&consent&&!in_flight;}
}
