// SPDX-License-Identifier: LGPL-2.1-only
// Made by design/signature-reborn-2026/pack_windows.py. The painted pieces of the dark Signatures' windows:
// left, top, width and height on the 512 sheet, then the size in units and the point each one hangs on.
namespace ThornArt
{
constexpr Frame frame{4.5f,
    {285,138,126,141,39.50f,43.92f,0.5860f,0.3813f}, // roof
    {4,172,126,137,39.50f,42.66f,0.5860f,0.6222f}, // foot
    {423,138,80,27,24.96f,8.53f,0.0000f,0.1852f}, // beam
    {142,172,92,30,28.76f,9.48f,0.0000f,0.6667f}, // sill
    {440,8,32,88,9.95f,27.49f,0.7381f,0.0000f}, // post
    {4,66,273,98,85.32f,30.49f,0.5000f,0.0570f}, // crest
    {138,210,33,62,10.40f,19.50f,0.5000f,0.9600f}}; // drop
constexpr Cut white{285,66,147,64,46.00f,19.92f,0.5000f,0.5000f};
constexpr Cut iris{419,173,67,67,21.00f,21.06f,0.5000f,0.5000f};
constexpr Cut pupil{246,172,12,61,3.79f,19.00f,0.5000f,0.5000f};
constexpr Cut briar{4,4,378,54,118.00f,16.97f,0.5000f,0.5000f};
constexpr Cut star{179,210,54,56,17.00f,17.42f,0.4979f,0.5020f};
}
namespace VesperArt
{
constexpr Frame frame{4.5f,
    {280,4,155,121,48.51f,37.95f,0.5459f,0.4152f}, // roof
    {4,113,148,131,46.20f,40.92f,0.6018f,0.5968f}, // foot
    {248,196,32,28,9.90f,8.75f,0.0000f,0.1226f}, // beam
    {360,172,64,27,19.96f,8.58f,0.0000f,0.8654f}, // sill
    {443,8,25,80,7.76f,24.92f,0.8617f,0.0000f}, // post
    {4,4,268,101,83.82f,31.52f,0.4980f,0.0340f}, // crest
    {160,153,76,61,23.80f,19.00f,0.5021f,0.9579f}}; // drop
constexpr Cut moth{259,133,89,55,27.72f,17.32f,0.4940f,0.5238f};
constexpr Cut fore{356,133,86,31,27.00f,9.75f,0.9717f,0.2989f};
constexpr Cut hind{450,100,54,32,17.00f,9.85f,0.9613f,0.9331f};
constexpr Cut body{476,4,25,67,7.87f,21.00f,0.5000f,0.7893f};
constexpr Cut links{164,113,83,32,26.00f,9.99f,0.5000f,0.5000f};
constexpr Cut star{450,140,51,51,16.00f,16.00f,0.5000f,0.5000f};
constexpr Cut grey{292,196,25,35,7.92f,11.00f,0.5000f,0.5000f};
}
namespace SeamArt
{
constexpr Frame frame{5.0f,
    {4,168,125,128,39.00f,40.05f,0.5712f,0.4963f}, // roof
    {287,68,125,134,39.00f,41.85f,0.5712f,0.5627f}, // foot
    {141,204,31,29,9.60f,9.00f,0.0000f,0.1417f}, // beam
    {141,168,60,28,18.60f,8.70f,0.0000f,0.8621f}, // sill
    {420,146,29,65,9.15f,20.40f,0.8607f,0.0000f}, // post
    {4,68,275,92,85.80f,28.80f,0.5000f,0.0339f}, // crest
    {420,68,76,66,23.73f,20.58f,0.4956f,0.9082f}}; // drop
constexpr Cut eye{213,168,63,47,19.80f,14.70f,0.5000f,0.5102f};
constexpr Cut barbs{4,4,480,56,150.00f,17.41f,0.5000f,0.5000f};
constexpr Cut slider{457,142,46,61,14.29f,19.00f,0.5000f,0.5789f};
constexpr Cut cross{284,210,30,32,9.50f,10.00f,0.5000f,0.5000f};
}
namespace MurmurArt
{
constexpr Frame frame{4.5f,
    {382,92,111,100,34.66f,31.31f,0.7610f,0.2549f}, // roof
    {261,92,113,106,35.26f,33.14f,0.7651f,0.7454f}, // foot
    {386,200,61,23,19.00f,7.30f,0.0000f,0.1771f}, // beam
    {192,206,61,23,19.15f,7.30f,0.0000f,0.8438f}, // sill
    {154,280,26,47,8.21f,14.74f,0.8426f,0.0000f}, // post
    {4,92,249,96,77.82f,30.10f,0.5000f,0.1237f}, // crest
    {79,196,26,72,8.04f,22.47f,0.4898f,0.9124f}}; // drop
constexpr Cut bough{4,4,480,80,150.00f,25.02f,0.0020f,0.5633f};
constexpr Cut bead{4,277,51,50,16.00f,15.65f,0.4964f,0.4925f};
constexpr Cut feather{338,299,45,24,14.00f,7.48f,0.5000f,0.5143f};
constexpr Cut crow0{4,196,67,73,21.00f,22.70f,0.6261f,0.3324f};
constexpr Cut crow1{265,206,67,61,21.00f,19.12f,0.6243f,0.3873f};
constexpr Cut crow2{79,276,67,37,21.00f,11.59f,0.6243f,0.6440f};
constexpr Cut crow3{188,237,67,55,21.00f,17.07f,0.6225f,0.7589f};
constexpr Cut crow4{340,231,67,60,21.00f,18.63f,0.6272f,0.7785f};
constexpr Cut crow5{263,275,67,50,21.00f,15.48f,0.6243f,0.7333f};
constexpr Cut crow6{415,275,67,48,21.00f,14.99f,0.6243f,0.4980f};
constexpr Cut crow7{113,196,67,72,21.00f,22.57f,0.6225f,0.3271f};
constexpr Cut perch{459,200,40,67,12.47f,21.00f,0.5243f,0.3170f};
}
