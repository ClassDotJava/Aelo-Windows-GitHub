/** Mesh contact response, independent of renderer. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>
namespace AurexaShoeContact {
// Bound the work instead of rejecting dense rigged shoes entirely.
inline int sampleVertex(int vertices,int sample,int count){
 if(vertices<=0||count<=0||sample<0||sample>=count||count>vertices)return -1;
 const auto begin=std::size_t(sample)*std::size_t(vertices)/std::size_t(count);
 const auto end=std::size_t(sample+1)*std::size_t(vertices)/std::size_t(count);
 // Deterministic jitter within disjoint strata avoids a fixed stride repeatedly
 // hitting just one foot or one side of a densely interleaved mesh.
 const std::uint32_t seed=std::uint32_t(sample)*2654435761u+1013904223u;
 return int(begin+std::size_t(seed)%(end-begin));
}
inline bool validSkinWeights(const float* weights,int joints){
 if(!weights||joints<=0)return false;
 float sum=0.f;
 for(int i=0;i<4;++i){
  if(!std::isfinite(weights[i])||weights[i]<0.f||weights[i]>=float(joints))return false;
  sum+=weights[i]-std::floor(weights[i]);
 }
 return sum>0.00001f;
}
inline int jointFoot(std::string_view joint){
 if(joint=="mFootLeft"||joint=="mToeLeft"||joint=="mAnkleLeft"||joint=="mKneeLeft"||
    joint=="L_FOOT"||joint=="L_LOWER_LEG")return 0;
 if(joint=="mFootRight"||joint=="mToeRight"||joint=="mAnkleRight"||joint=="mKneeRight"||
    joint=="R_FOOT"||joint=="R_LOWER_LEG")return 1;
 return -1;
}
// The caller has validated the packed weights against this palette.
inline int weightedFoot(const float* weights,const int* jointFeet){
 float footWeights[2]={0.f,0.f};
 float total=0.f;
 for(int i=0;i<4;++i){
  const int joint=int(weights[i]);
  const float weight=weights[i]-float(joint);
  const int foot=jointFeet[joint];
  total+=weight;
  if(foot>=0)footWeights[foot]+=weight;
 }
 const int foot=footWeights[1]>footWeights[0]?1:0;
 return footWeights[foot]>total*.5f?foot:-1;
}
// PBR opaque surfaces ignore legacy TE alpha and base-color alpha. Blended and
// masked PBR surfaces use their resolved material alpha; legacy uses TE alpha.
inline bool visibleFace(float legacyAlpha,bool pbr,bool opaque,float materialAlpha){
 const float alpha=pbr?(opaque?1.f:materialAlpha):legacyAlpha;
 return std::isfinite(alpha)&&alpha>=.15f;
}
// Where a mesh meets the floor: the lowest height that several of its vertices
// share (within 8 mm). A stiletto tip or a thin outsole is a small cluster and
// counts; one stray vertex below the shoe does not. Without any such cluster
// (a sparse low-poly sole), the lowest percentile is used.
inline float contactHeight(std::vector<float>& samples){
 if(samples.size()<3)return std::numeric_limits<float>::infinity();
 std::sort(samples.begin(),samples.end());
 const std::size_t need=std::clamp<std::size_t>(samples.size()/400,3,6);
 for(std::size_t i=0;i+need-1<samples.size();++i)
  if(samples[i+need-1]-samples[i]<=.008f)return samples[i];
 return samples[samples.size()/100];
}
// Vertices to read from one face: in proportion to its share of the mesh, but
// never so few that a small face (a heel tip, an outsole rim) is missed.
inline int faceSamples(int faceVertices,int meshVertices,int meshBudget){
 if(faceVertices<=0||meshVertices<=0)return 0;
 const double share=double(meshBudget)*double(faceVertices)/double(meshVertices);
 return std::min(faceVertices,std::max(48,int(share)));
}
// ---------------------------------------------------------------------------
// What you stand on. Everything below is about one click: the soles of whatever
// is on your feet go on the floor you see, and stay there.

// Only what moves with the foot itself. A hem that hangs from the shin is not a sole.
inline int soleJoint(std::string_view joint){
 if(joint=="mAnkleLeft"||joint=="mFootLeft"||joint=="mToeLeft"||joint=="L_FOOT")return 0;
 if(joint=="mAnkleRight"||joint=="mFootRight"||joint=="mToeRight"||joint=="R_FOOT")return 1;
 return -1;
}
// A place at a foot: how far along it from the ankle and how far across, in
// foot lengths (ankle to toe), and its height in metres.
struct FootSpot{float along=0.f,across=0.f,height=0.f;};
// How far along the ball of the foot and the toes are. Flat: about .5 and 1.
// On high heels the foot points down and both come closer to the ankle.
struct FootPlan{float ball=.5f,toe=1.f;};
inline bool underFoot(const FootPlan& plan,float along,float across){
 return along>-.5f&&along<plan.toe+.8f&&std::abs(across)<.45f;
}
// Does this carry the foot? A sole runs along under the middle of the foot and
// is there under the heel. The hem of wide trousers only crosses in front of the
// foot and behind it, an anklet sits above it and toenails only reach the toes.
template<class Spots> bool carries(const FootPlan& plan,const Spots& spots,float low,float allowance){
 int middle=0,heel=0;float top=low,from=plan.toe+1.f,to=-1.f;
 for(const auto& spot:spots){
  top=std::max(top,spot.height);
  if(std::abs(spot.across)<.3f&&spot.along>plan.ball-.3f&&spot.along<plan.toe+.15f&&spot.height<=low+allowance){
   ++middle;from=std::min(from,spot.along);to=std::max(to,spot.along);
  }
  if(std::abs(spot.across)<.35f&&spot.along<.25f&&spot.height<=low+.3f)++heel;
 }
 return middle>=3&&heel>=3&&to-from>=.3f*std::clamp(plan.toe,.3f,1.f)&&
  top-low>=.008f; // flatter than that is a shadow or a decal
}
// Without a mesh body: how far the sole of the avatar's own foot is under its
// foot bone, measured on the mesh it comes with (lengths as for FootSpot). The
// old heel and platform sliders move the bone and the sole by different amounts.
inline float ownSole(float footLength,float heel,float platform){
 return footLength*(.054f-.087f*std::clamp(heel,0.f,1.f)-.034f*std::clamp(platform,0.f,1.f));
}
// One thing you wear, at one foot.
struct Carrier{
 float low=std::numeric_limits<float>::infinity(); // its lowest part
 bool shoe=false;    // made for the feet, not a body or trousers that reach them
 bool carries=false;
 bool seen=true;     // its pictures are loaded, so what is hidden is known
};
// Which of them you stand on, or -1: the lowest one that carries the foot. A
// body whose hidden parts are not known yet does not win from a shoe.
inline int standingOn(const std::vector<Carrier>& worn){
 bool shoe=false;
 for(const auto& w:worn)shoe|=w.shoe&&w.carries&&std::isfinite(w.low);
 int best=-1;
 for(int i=0;i<int(worn.size());++i){
  const auto& w=worn[std::size_t(i)];
  if(!w.carries||!std::isfinite(w.low)||(shoe&&!w.shoe&&!w.seen))continue;
  if(best<0||w.low<worn[std::size_t(best)].low)best=i;
 }
 if(best>=0)return best;
 // Nothing with a whole sole (a hoof, a peg): the lowest thing made for the foot.
 for(int i=0;i<int(worn.size());++i){
  const auto& w=worn[std::size_t(i)];
  if(w.shoe&&std::isfinite(w.low)&&(best<0||w.low<worn[std::size_t(best)].low))best=i;
 }
 return best;
}
// The floor under your left foot, your right foot and you. 'told' is where the
// region says you stand, which can be a few centimetres out. The floor you see
// counts, unless it is too far from that to be the one you stand on.
struct Floors{float left,right;};
inline float seenFloor(float seen,float told){
 return std::isfinite(seen)&&seen-told<=.15f&&told-seen<=.35f?seen:told;
}
inline Floors floorsUnder(float left,float right,float middle,float told){
 middle=seenFloor(middle,told);
 // A foot over an edge or through the front of a step does not decide.
 left=std::min(std::isfinite(left)?seenFloor(left,told):middle,middle+.04f);
 right=std::min(std::isfinite(right)?seenFloor(right,told):middle,middle+.04f);
 if(left<middle-.06f&&right<middle-.06f)left=right=middle;
 return {left,right};
}
// Soles touch the floor and press in by this much, so no light shows under them.
inline constexpr float press=.003f;
// How far to go up (or down) until the lowest sole is on its floor. A raised
// foot never pulls you into the ground. NaN without a sole.
inline float liftToFloor(float leftSole,float rightSole,const Floors& floors){
 float lift=-std::numeric_limits<float>::infinity();
 if(std::isfinite(leftSole))lift=std::max(lift,floors.left-leftSole);
 if(std::isfinite(rightSole))lift=std::max(lift,floors.right-rightSole);
 return std::isfinite(lift)?lift-press:std::numeric_limits<float>::quiet_NaN();
}
inline float spread(const std::vector<float>& samples){
 if(samples.empty())return 0.f;
 const auto [least,most]=std::minmax_element(samples.begin(),samples.end());
 return *most-*least;
}
// How many readings make a height, and how alike they are when you stand.
inline constexpr std::size_t settleSamples=9;
inline constexpr float steadyWithin=.03f;
// The height to keep, from readings taken while you stand: the middle one, so a
// sway in the standing animation never moves you. When the feet lift, one of the
// higher readings: those are the moments a foot is down. Empty gives NaN.
inline float settledHeight(std::vector<float> samples){
 if(samples.empty())return std::numeric_limits<float>::quiet_NaN();
 const bool lifts=spread(samples)>steadyWithin;
 std::sort(samples.begin(),samples.end());
 if(lifts)return samples[(samples.size()-1)*3/4];
 const std::size_t middle=samples.size()/2;
 return samples.size()%2?samples[middle]:(samples[middle-1]+samples[middle])*.5f;
}
// One frame of the glide to a new height; reaches it exactly when close.
inline float glideTo(float current,float target,float seconds){
 const float gap=target-current;
 return std::abs(gap)<.0015f?target:current+gap*(1.f-std::exp(-9.f*std::clamp(seconds,0.f,.1f)));
}
// Tells when your soles left the floor for good: other feet from your body's
// HUD, another stand, another floor. A sway or one step does not count, and it
// gets less particular each time, so a restless stand can't keep moving you.
class Watch{
public:
 void reset(){mCount=0;mSlack=first;mNext=0.;}
 // 'off' is how far the height you need is from the one you have. Asked twice a second.
 bool wantsFix(float off,double now){
  if(!std::isfinite(off))return false;
  mLast[std::size_t(mCount++)%mLast.size()]=off;
  if(mCount<int(mLast.size())||now<mNext)return false;
  std::vector<float> all(mLast.begin(),mLast.end());
  if(spread(all)>.02f)return false;
  std::sort(all.begin(),all.end());
  if(std::abs(all[all.size()/2])<=mSlack)return false;
  mCount=0;mNext=now+4.;mSlack=std::min(.04f,mSlack*1.6f);
  return true;
 }
private:
 static constexpr float first=.012f;
 std::array<float,6> mLast{};
 int mCount=0;
 float mSlack=first;
 double mNext=0.;
};
// Moving the hover slider yourself: this much is how you like these shoes, and
// is kept for them. More than that means you want to be somewhere else.
inline constexpr float nudgeMost=.12f;
}
