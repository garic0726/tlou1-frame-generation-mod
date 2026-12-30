// How opaque is the HUD at each pixel? The game has the finished picture and the same without the HUD, nothing in between. NVIDIA reckons with
//     shown = hud + (1 - opacity) * clean
// and puts hud and opacity over the picture in between. Where the two pictures are the same there is no HUD. Elsewhere two things are known:
// 1. The opacity is at least what makes the hud's own colour lie between 0 and the opacity. That is exact for white and for black, and so for their soft edges
//    and shadows, and near enough for dark half transparent panels.
// 2. Through a HUD of this opacity no more than (1 - opacity) of the clean picture's detail can be seen. Where less is seen, it is more opaque: behind the
//    weapon the game shows the picture itself, blurred. With the first rule alone that part came out as sharp rubbish (tests/play_hud.h measures it).
//    Looked at in four small squares with the pixel at a corner each; the one that shows least counts, so that a white number beside it does no harm.
Texture2D<float4> shown : register(t0);
Texture2D<float4> clean : register(t1);
RWTexture2D<unorm float> opacity : register(u0);
static const float SAME = 1.5 / 1023; // two pictures of ten bits
float most(float3 c) { return max(c.r, max(c.g, c.b)); }
[numthreads(8, 8, 1)]
void main(int2 p : SV_DispatchThreadID)
{
    const float3 f = shown[p].rgb, h = clean[p].rgb, d = f - h;
    if (most(abs(d)) < SAME) { opacity[p] = 0; return; }
    const float least = most(d > 0 ? d / max(1 - h, 1e-3) : -d / max(h, 1e-3));
    uint wide, high;
    shown.GetDimensions(wide, high);
    const int apart = max(1u, (high + 540) / 1080); // in 4K everything is twice as large
    float3 a[25], b[25]; float has[25]; // around it: both pictures, and whether there is a HUD
    int i;
    [unroll] for (i = 0; i < 25; i++)
    {
        const int2 q = p + int2(i % 5 - 2, i / 5 - 2) * apart; // beyond the edge both are 0
        a[i] = shown[q].rgb; b[i] = clean[q].rgb; has[i] = most(abs(a[i] - b[i])) >= SAME;
    }
    float through = 1;
    [unroll] for (int k = 0; k < 4; k++)
    {
        float n = 0; float3 f1 = 0, f2 = 0, h1 = 0, h2 = 0;
        [unroll] for (i = 0; i < 9; i++)
        {
            const int j = (k & 1) * 2 + i % 3 + ((k >> 1) * 2 + i / 3) * 5;
            n += has[j]; f1 += has[j] * a[j]; f2 += has[j] * a[j] * a[j]; h1 += has[j] * b[j]; h2 += has[j] * b[j] * b[j];
        }
        const float detail = dot(max(h2 / n - h1 / n * (h1 / n), 0), 1), seen = dot(max(f2 / n - f1 / n * (f1 / n), 0), 1);
        if (detail >= 12 * SAME * SAME) through = min(through, sqrt(seen / detail)); // a plain surface says nothing
    }
    opacity[p] = saturate(max(least, 1 - through));
}
