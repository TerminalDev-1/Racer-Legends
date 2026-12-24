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
file people "people.bin"
file words "words.gz"
