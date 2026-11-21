| regs.inc: the register allocation of steps 1 to 3, and the call macros.
| See docs/m1-hello/HELLO_DESIGN.md, section 4.
|
| Scratch, destroyed by any routine: %d0 %d1 %d2 %a0 %a2.
| Return addresses: %a6 for level 1, %a5 for level 2.

#define CUR             %a1     /* text cursor */
#define CRC_READ        %d7     /* step 2: the CRC read */
#define LOOP            %d7     /* from the Video RAM line on: evidence loops */
#define VR_ZERO         %d6     /* bit n: data bit n read 0 when written 1 */
#define VR_ONE          %d5     /* bit n: data bit n read 1 when written 0 */
#define VR_ADDR         %d4     /* bits 0-15 lines with no effect; 31 pair, 16-19, 20-23 */
#define VR_MISC         %d3     /* bit 15 data pair, bits 0-4, 8-12; bits 16-31 bad cells */
#define CELL1           %a3     /* value read from bad cell 1 */
#define CELL2           %a4     /* value read from bad cell 2 */
#define CELL3           %a7     /* value read from bad cell 3: no stack before M2 */

| Level 1: called from start or report, returns through %a6.
.macro CALL1 label
        lea     .Lret\@(%pc),%a6
        bra     \label
.Lret\@:
.endm

.macro RET1
        jmp     (%a6)
.endm

| Level 2: leaves called from level-1 routines, returns through %a5.
.macro CALL2 label
        lea     .Lret\@(%pc),%a5
        bra     \label
.Lret\@:
.endm

.macro RET2
        jmp     (%a5)
.endm
