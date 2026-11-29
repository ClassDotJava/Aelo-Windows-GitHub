/** Mesh contact response, independent of renderer. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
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
// Assign each vertex once. Rig weights disambiguate close or crossed feet,
// while the spatial bounds still reject vertices outside the sole area.
inline int sampleFoot(float leftDistanceSquared,float rightDistanceSquared,float leftHeight,float rightHeight,int riggedFoot=-1){
 if(!std::isfinite(leftDistanceSquared)||!std::isfinite(rightDistanceSquared)||!std::isfinite(leftHeight)||!std::isfinite(rightHeight))return -1;
 const bool left=leftDistanceSquared<.36f&&leftHeight>-1.f&&leftHeight<.55f;
 const bool right=rightDistanceSquared<.36f&&rightHeight>-1.f&&rightHeight<.55f;
 if(riggedFoot==0&&left&&leftDistanceSquared<=rightDistanceSquared+.04f)return 0;
 if(riggedFoot==1&&right&&rightDistanceSquared<=leftDistanceSquared+.04f)return 1;
 if(leftDistanceSquared<=rightDistanceSquared)return left?0:-1;
 return right?1:-1;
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
// Estimate the sole per mesh so a dense body cannot drown out a separate
// lower-density outsole.
inline bool lowerSole(std::vector<float>& samples,float& sole){
 const float height=contactHeight(samples);
 if(!(height<sole))return false;
 sole=height;
 return true;
}
// Vertices to read from one face: in proportion to its share of the mesh, but
// never so few that a small face (a heel tip, an outsole rim) is missed.
inline int faceSamples(int faceVertices,int meshVertices,int meshBudget){
 if(faceVertices<=0||meshVertices<=0)return 0;
 const double share=double(meshBudget)*double(faceVertices)/double(meshVertices);
 return std::min(faceVertices,std::max(48,int(share)));
}
// The height your shoes need, from several measurements taken while you stand:
// the middle one, so a heel lift or sway in the standing animation never
// moves you. Empty input gives NaN.
inline float settledHeight(std::vector<float> samples){
    if(samples.empty())return std::numeric_limits<float>::quiet_NaN();
    std::sort(samples.begin(),samples.end());
    const size_t middle=samples.size()/2;
    return samples.size()%2?samples[middle]:(samples[middle-1]+samples[middle])*.5f;
}
// How many measurements make a settled height.
inline constexpr size_t settleSamples=7;
// One step of the glide to a new height; reaches it exactly when close.
inline float glideTo(float current,float target){
    const float gap=target-current;
    return std::abs(gap)<.003f?target:current+gap*.35f;
}
inline float advance(float current,float correction,float clearance,float maximum,float smoothing){
 if(!std::isfinite(current)||!std::isfinite(correction)||!std::isfinite(clearance)||!std::isfinite(maximum)||!std::isfinite(smoothing))return std::isfinite(current)?current:0.f;
 const float target=std::clamp(current+correction+std::clamp(clearance,-.05f,.1f),-.3f,std::clamp(maximum,.05f,.5f));
 float result=current+(target-current)*(1.f-std::exp(-.35f/std::clamp(smoothing,.1f,2.f)));
 return std::abs(result-current)<.004f?current:result;
}
}
