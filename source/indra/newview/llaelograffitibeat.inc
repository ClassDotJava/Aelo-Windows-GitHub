// SPDX-License-Identifier: LGPL-2.1-only
// The crew is a drum machine. This says what each of them plays: the steps in
// two bars of sixteenths and how hard, the same hits as in the recordings, so
// everyone hops exactly when you hear them.
namespace Graffiti
{
struct Hit {S32 step;F32 hard;};
struct Score {const Hit* hits;S32 count;};
constexpr Hit kicks[]={{0,1.f},{3,.72f},{10,.92f},{16,1.f},{19,.66f},{25,.6f},{26,.92f}};
constexpr Hit snares[]={{4,1.f},{12,1.f},{15,.26f},{20,1.f},{23,.2f},{28,1.f},{31,.34f}};
constexpr Hit voices[]={{2,1.f},{7,.5f},{8,.85f},{14,.8f},{18,.9f},{21,.55f},{24,.85f},{27,.5f},{30,.95f}};
constexpr Hit hats[]={{0,.62f},{2,.95f},{4,.62f},{6,.95f},{8,.62f},{10,.95f},{12,.62f},{14,.95f},
    {16,.62f},{18,.95f},{20,.62f},{22,.95f},{24,.62f},{26,.95f},{28,.62f},{30,.95f}};
constexpr Hit scratches[]={{4,.5f},{6,1.f},{7,.8f},{13,.9f},{20,.5f},{22,1.f},{23,.9f},{30,1.f}};
constexpr Hit basses[]={{0,1.f},{3,.8f},{6,.7f},{10,.9f},{14,.8f},{16,1.f},{19,.8f},{22,.7f},{26,.8f},{29,.6f},{30,.8f}};
constexpr Hit chords[]={{0,1.f},{11,.62f},{16,1.f},{26,.8f}};
constexpr Hit shakers[]={{12,1.f},{28,1.f},{5,.5f},{21,.5f},{22,.4f},{29,.7f},
    {1,.3f},{3,.3f},{7,.3f},{9,.3f},{11,.3f},{13,.3f},{15,.3f},{17,.3f},{19,.3f},{23,.3f},{25,.3f},{27,.3f},{31,.3f}};
constexpr Score scores[]={{kicks,S32(std::size(kicks))},{snares,S32(std::size(snares))},{voices,S32(std::size(voices))},{hats,S32(std::size(hats))},
    {scratches,S32(std::size(scratches))},{basses,S32(std::size(basses))},{chords,S32(std::size(chords))},{shakers,S32(std::size(shakers))}};
static_assert(std::size(scores)==AeloBeat::Parts);

// How loud a part still rings at a place in the beat: 1 on a hard hit, and gone in a tenth of a second.
inline F32 loudness(AeloBeat::Part part,F32 at)
{
    if(at<0.f)return 0.f;
    F32 loud=0.f;
    for(S32 i=0;i<scores[part].count;++i)
    {
        const auto& hit=scores[part].hits[i];
        F32 since=std::fmod(at-hit.step,F32(AeloBeat::Steps));
        if(since<0.f)since+=AeloBeat::Steps;
        if(since<5.f && since<=at)loud=llmax(loud,hit.hard*std::exp(-since*AeloBeat::Step/.12f));
    }
    return loud;
}
}
