#include "os.h"
#include "diag.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "keyb.h"

#include "lc_io.h"

#define LEFT_SHIFT	0x2A
#define RIGHT_SHIFT	0x36
#define CTRL		0x1D
#define ALT		0x38
#define CAPS_LOCK	0x3A
#define NUM_LOCK	0x45
#define SCROLL_LOCK	0x46
#define DEL		0x53

#define KEY_F1		0x80
#define KEY_F2		(KEY_F1 + 1)
#define KEY_F3		(KEY_F2 + 1)
#define KEY_F4		(KEY_F3 + 1)
#define KEY_F5		(KEY_F4 + 1)
#define KEY_F6		(KEY_F5 + 1)
#define KEY_F7		(KEY_F6 + 1)
#define KEY_F8		(KEY_F7 + 1)
#define KEY_F9		(KEY_F8 + 1)
#define KEY_F10		(KEY_F9 + 1)
#define KEY_F11		(KEY_F10 + 1)
#define KEY_F12		(KEY_F11 + 1)



static const unsigned char l_map[] = { // Shifted with Caps Lock:On or Caps Lock:Off
	0, 0x1B,
	'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
	'\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
	'\n', 0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'',
	'`', '\\', '#', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
	0, 0, 0, ' ', 0, 
	KEY_F1,	KEY_F2,	KEY_F3,	KEY_F4,	KEY_F5,KEY_F6,	KEY_F7,	KEY_F8,	KEY_F9,	KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12
};
static const unsigned char u_map[] = { // Shifted or Caps Lock:On
	0, 0x1B,
	'!', '"', '\xA3', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
	'\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}',
	'\n', 0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '@',
	'\xAC', '|', '~', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?',
	0, 0, 0, ' ', 0, 
	KEY_F1,	KEY_F2,	KEY_F3,	KEY_F4,	KEY_F5,KEY_F6,	KEY_F7,	KEY_F8,	KEY_F9,	KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12 };

struct keyb_status {
	u32 shifted : 1;
	u32 ctrled : 1;
	u32 alted : 1;
	u32 numlocked : 1;
	u32 capslocked : 1;
	u32 scrolllocked : 1;
	u32 saw_break_code : 1;
};

static unsigned char convert(unsigned int key)
{
	static struct keyb_status status;
	unsigned char temp;

	if(key >= 0x80) {
		status.saw_break_code = true;
		key &= 0x7F;
	}
	if(status.saw_break_code) {
		if (key == LEFT_SHIFT || key == RIGHT_SHIFT)
			status.shifted = false;
		if (key == CTRL)
			status.ctrled = false;
		if (key == ALT)
			status.alted = false;
		if(key == CAPS_LOCK)
			status.capslocked = false;
		status.saw_break_code = false;
		return 0;
	}

	if(key == LEFT_SHIFT || key == RIGHT_SHIFT) {
		status.shifted = true;
		return 0;
	}
	if(key == CTRL) {
		status.ctrled = true;
		return 0;
	}
	if(key == ALT) {
		status.alted = true;
		return 0;
	}
	if(key == CAPS_LOCK) {
		status.capslocked = true;
		return 0;
	}

	if(status.capslocked){
		if (status.shifted)
			temp = l_map[key];
		else
			temp = u_map[key];
	}else{
		if (status.shifted)
			temp = u_map[key];
		else
			temp = l_map[key];
	}
	return temp;
}

void keyb_main(void) {
	u8 temp;
		
	grab_ioports(0x60, 1);
	
	while(1) {
		wait_for_irq(1);
		
		temp = convert(inportb(0x60)); /* grab & convert */
		
		if (temp != 0){
			if(temp != KEY_F1) {
				handle_keypress(temp);
			}else{
				// run the console chooser;
			}
		}
	}
}
