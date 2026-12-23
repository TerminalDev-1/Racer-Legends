// Puts the files of the game inside the program itself.
.section .rdata,"dr"
.macro file name path
  .globl \name
  .globl \name\()_end
  .balign 16
\name:
  .incbin "\path"
\name\()_end:
  .byte 0
.endm
file barlow_600 "fonts/barlow-600.ttf"
file barlow_700 "fonts/barlow-700.ttf"
file barlow_800 "fonts/barlow-800.ttf"
file barlow_condensed_600 "fonts/barlow-condensed-600.ttf"
file barlow_condensed_700 "fonts/barlow-condensed-700.ttf"
file barlow_condensed_800 "fonts/barlow-condensed-800.ttf"
file people "../../public/people.bin"
file words "words.gz"
