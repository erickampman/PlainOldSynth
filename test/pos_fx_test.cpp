// test/pos_fx_test.cpp — the effect's delay line (ModDelay) never keeps a NaN or infinity (see
// STABILITY.md). In every mode, at both ends of Feedback and Spread, one bad input sample leaves the
// output finite, and the sound goes on.
// Prints "ALL PASS" on success; ctest looks for exactly that.

#include "Effects/ModDelay.hpp"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace plainoldsynth;

int main() {
   constexpr uint32_t kN = 512;
   const float inf = std::numeric_limits<float>::infinity();
   const float big = std::numeric_limits<float>::max();
   const struct { const char* name; float l, r; } bads[] = {
      {"NaN", std::numeric_limits<float>::quiet_NaN(), 0.0f}, {"NaN on the right", 0.0f, std::numeric_limits<float>::quiet_NaN()},
      {"infinity", inf, inf}, {"opposite infinities", inf, -inf}, {"a huge sample", big, big},
   };
   int fails = 0, runs = 0;
   for (int mode = kFxFlanger; mode < kFxModeCount; ++mode)
      for (const float feedback : {-0.95f, 0.0f, 0.95f})
         for (const float spread : {0.0f, 0.5f, 1.0f})
            for (const auto& bad : bads) {
               ModDelay fx;
               fx.setSampleRate(48000.0);
               fx.setMode(mode);
               fx.setTime(0.0f);
               fx.setFeedback(feedback);
               fx.setSpread(spread);
               fx.setMix(1.0f);        // the delayed sound alone
               bool  finite = true;
               float last = 0.0f;
               for (int k = 0; k < 60; ++k) {
                  float L[kN], R[kN];
                  for (uint32_t i = 0; i < kN; ++i)
                     L[i] = R[i] = 0.1f * float(std::sin(2.0 * 3.14159265358979 * 440.0 * (k * int(kN) + int(i)) / 48000.0));
                  if (k == 10) { L[100] = bad.l; R[100] = bad.r; }
                  fx.process(L, R, kN, 120.0);
                  for (uint32_t i = 0; i < kN; ++i) {
                     finite = finite && std::isfinite(L[i]) && std::isfinite(R[i]);
                     if (k == 59) last = std::fmax(last, std::fmax(std::fabs(L[i]), std::fabs(R[i])));
                  }
               }
               ++runs;
               if (!finite || !(last > 0.01f)) {
                  std::printf("FAIL: mode %d, feedback %.2f, spread %.1f, %s: %s, last block's peak %g\n", mode, feedback,
                              spread, bad.name, finite ? "finite" : "not finite", last);
                  ++fails;
               }
            }
   std::printf("%d runs, %d failed\n", runs, fails);
   if (!fails) std::printf("ALL PASS\n");
   return fails ? 1 : 0;
}
