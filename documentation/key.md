|Key|CODE+|Shift|Unshifted|Shifted|Comment|
|---|-----|-----|---------|-------|-------|
|M REL|L IND||0x06|0x06|M Rel releases the margin, L Ind indents by 5 spaces from left|
|L MAR|R MAR||0x0B|0x0B|L MAR sets left margin, R MAR sets right margin|
|T SET|TCLR||0x08|0x08|T SET sets a TAB stop, T CLR clears tabs|
|PITCH|||0x11|0x11|toggles pitch, but no guarantee which pitch was previously selected|
|WORD OUT|LINE OUT||0x9D|0x9D|WORD OUT deletes the word under the cursor, LINE OUT deletes the line back left from current H position|
|BACKSPACE|EXPR.||0x03|0x03|BACKSPACE moves left 1 full space (can be held down to keep stepping one char at a time). EXPR. is Express left, which speedily goes to the left margin|
|BS 1/2|||0x1D|0x1D|BS 1/2 moves left 1/2 space|
|RELOC|||0x0C|0x0C|RELOC goes back to the end of the current typed line after having back spaced left to erase a word and fixed the word, then get back to end of typed so far line|
|DELETE|ERASE||0x04|0x04|DELETE backs up and lifts off the letter under the cursor. ERASE is used to erase the current block of memory data|
|w|<|W|0x77|0x57|The letter W, CODE+W or CODE+w emits the < less than symbol|
|r|STORE|R|0x72|0x52|The letter R, CODE+R or CODE+r starts recording keys into memory as they are also typed, for eventual playback|
|p|END|P|0x70|0x50|The letter P, CODE+P or CODE+p ends recording keys into memory, for eventual playback|
|t|PRINT|T|0x74|0x54|The letter T, CODE+T or CODE+t plays back whatever was in memory. space bar can stop the replay|
|y|Pilcrow|Y|0x79|0x59|The letter Y, CODE+Y or CODE+y emits the picrow symbol|
|u|>|U|0x75|0x55|The letter U, CODE+U or CODE+u emits the > greater than symbol|
|z|Section|Z|0x7A|0x5A|The letter Z, CODE+Z or CODE+z emits the section symbol|
|x|SQUARE|X|0x78|0x58|The letter X, CODE+X or CODE+x emits the square symbol|
|v|CUBE|V|0x76|0x56|The letter V, CODE+V or CODE+v emits the cube symbol|
|3|CTR|#|0x33|0x23|The digit 3, CTR centers the carriage, and typing causes 1/2 backspaces until TAB or RETURN which emits the stored text to center|
|4|RMF|$|0x34|0x24|The digit 4, RMF Right Margin Flush moves to right magin, typing does full backspace until TAB or RETURN which emots the stored text to the right margin|
|6||CENT|0x36|0x20|The digit 6, shifted this emits 0x20 which is typed as the cent symbol where the 0x00 is the code for space|
|7|WORD SPELL|&|0x37|0x26|The digit 7, shifted emits 0x26, CODE+7 toggles WORD SPELL dictionary on/off|
|8|ADD|*|0x38|0x2A|The digit 8, CODE+8 adds the last word beeped by word spell to the sub-dictionary|
|9|DEL|OPEN-PAREN|0x39|0x28|The digit 9, CODE+9 deletes an entry from the sub-dictionary|
|0|PRINT S. DICT|CLOSE-PAREN|0x30|0x29|The digit 0, CODE+0 prints a report of the number of sub dictionary words and the words|

CODE key down 0x88
CODE key up 0x89
REPEAT key down 0x8E
REPEAT key up 0x8F
SPACE 0x00
Holding down space bar emits the initial 0x00, then after a second emits 0x8E until the space bar is released, then emits 0x8F
Backspace emits an initial 0x03, then after a second emits 0x8E until the space bar is released, then emits 0x8F
Pitch key doesn't work while in STORE mode. 
