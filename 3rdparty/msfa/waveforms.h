/*

   Operator waveforms for the TX81Z family (YM2414/OPZ): 8 shapes,
   described by Aaron Giles' ymfm core (we only have the diagrams of
   the real chip to judge from). The shapes are phase domain
   transformations of the operator sine, so every FM engine of this
   library can apply them with its own sine generator:

       0: sine                    4: sine, even (shape at 2x phase)
       1: sin^2                   5: sin^2, even
       2: half sine (2nd half 0)  6: half sine, even
       3: sin^2, 2nd half 0       7: sin^2, 2nd half 0, even

   Phase domain (all three engines of this library): the operator
   phase accumulates in a 32 bit register, but every sine lookup
   (msfa Sin::lookup, MKI/OPL log tables) indexes one period within
   the lower 24 bits - one period = 2^24 phase units. The helpers
   here are engine independent and follow the ymfm construction: the
   engine evaluates the base shape at twice the phase for the even
   shapes (waveformPhaseDoubled) while the second-half mask for
   2..7 (waveformSecondHalfZero) keeps the ORIGINAL phase, squares
   the sine value for the sin^2 shapes (waveformSquared, sign
   preserved like the ymfm log domain doubling) and takes the
   absolute value for 6/7 (the ymfm table masks the sign bit of the
   doubled phase for 6/7, so those shapes are always positive).

   MIT License.  use at your own risk.
*/

#ifndef _WAVEFORMS_H
#define _WAVEFORMS_H

#include <stdint.h>

// the operator waveform index is valid 0..7, 8 = custom table
#define WAVEFORM_COUNT       8
#define WAVEFORM_CUSTOM      8

// the even shapes 4..7 evaluate the base shape at twice the phase
inline bool waveformPhaseDoubled(uint8_t wf) {
  return (wf & 4) != 0;
}

// the shapes 2..7 produce silence in the second half of the period
inline bool waveformSecondHalfZero(uint8_t wf) {
  return wf >= 2;
}

// the shapes 1/3/5/7 use sin^2 instead of sin (keeps the sign)
inline bool waveformSquared(uint8_t wf) {
  return (wf & 1) != 0;
}

// the shapes 6/7 use the absolute value of the doubled phase sine
inline bool waveformRectified(uint8_t wf) {
  return (wf & 6) == 6;
}

// squares a sine table value in its own scale (sign preserved):
// sin^2(x) = sin(x) * |sin(x)|. The msfa sine tables (Sin::lookup)
// return Q24 (2^24 = full scale), so squaring shifts by 2*24-24 = 24
// to keep the table scale.
inline int32_t waveformSquareQ24(int32_t y) {
  return (int32_t)(((int64_t)y * ((y < 0) ? -y : y)) >> 24);
}

// bit 23 of the phase: second half of the 2^24 period
#define WAVEFORM_HALF_PHASE 0x00800000u

#endif // _WAVEFORMS_H
