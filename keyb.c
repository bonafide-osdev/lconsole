#include "os.h"
#include "diag.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "keyb.h"

#include "lc_io.h"
#include "screen.h"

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

extern pid_t console_ipc;

extern struct lconsole_s {
	int vcon_id;
	int last_id;
	size_2d size;
	char *buffer;
} lconsole_status;

static const unsigned char l_map[] = { // Shifted with Caps Lock:On or Caps Lock:Off
	0, 0x1B,
	'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
	'\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
	'\n', 0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'',
	'`', '#', '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
	0, 0, 0, ' ', 0, 
	KEY_F1,	KEY_F2,	KEY_F3,	KEY_F4,	KEY_F5,KEY_F6,	KEY_F7,	KEY_F8,	KEY_F9,	KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12
};
static const unsigned char u_map[] = { // Shifted or Caps Lock:On
	0, 0x1B,
	'!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
	'\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}',
	'\n', 0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"',
	'\xAC', '|', '~', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?',
	0, 0, 0, ' ', 0, 
	KEY_F1,	KEY_F2,	KEY_F3,	KEY_F4,	KEY_F5,KEY_F6,	KEY_F7,	KEY_F8,	KEY_F9,	KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12 };

struct keyb_status { // what status the keyboard is in (random says its not good , someone can fix it if there is a real problem)
	u32 shifted : 1;
	u32 ctrled : 1;
	u32 alted : 1;
	u32 numlocked : 1;
	u32 capslocked : 1;
	u32 scrolllocked : 1;
	u32 saw_break_code : 1;
};

static unsigned char convert(unsigned int key) // converts a scan code to a key char
{
	static struct keyb_status status;
	unsigned char temp;

	if(key >= 0x80) { // break code
		status.saw_break_code = true; // key was release (not pressed)
		key &= 0x7F; // drop the highest bit (making normal keycode)
	}
	if(status.saw_break_code) { // was it a break code ?
		if (key == LEFT_SHIFT || key == RIGHT_SHIFT)
			status.shifted = false; // release the shift key
		if (key == CTRL)
			status.ctrled = false; // release the ctrl key
		if (key == ALT)
			status.alted = false; // release the alt key
		status.saw_break_code = false;
		return 0; // bail now (no key char to return)
	}

	if(key == LEFT_SHIFT || key == RIGHT_SHIFT) {
		status.shifted = true; // shift pressed
		return 0; // bail now (no key char to return)
	}
	if(key == CTRL) {
		status.ctrled = true; // ctrl pressed
		return 0; // bail now (no key char to return) 
	}
	if(key == ALT) {
		status.alted = true; // alt pressed
		return 0; // bail now (no key char to return)
	}
	if(key == CAPS_LOCK) {
		if(status.capslocked == true){ // caps lock pressed
			status.capslocked = false; // Off (should turn caps lock light off)
		}else{
			status.capslocked = true;  // On (should turn caps lock light on)
		}
		return 0; // bail now (no key char to return)
	}

	if(status.capslocked){ // is caps lock on atm
		if (status.shifted) // shift is pressed too
			temp = l_map[key]; // return lower case letter
		else // shift isnt pressed
			temp = u_map[key]; // return uper case letter
	}else{ // caps lock off
		if (status.shifted) // shift is pressed
			temp = u_map[key]; // return upper case
		else // shift isnt pressed
			temp = l_map[key]; // return lower case
	}
	return temp; // return the key that was pressed
}

// handles the keyboard input
void keyb_main(void) {
	u8 temp;
	//char buff[80]; // needed for creating output messages (cant use printf here)
	grab_ioports(0x60, 1); // take control of the input port
	
	while(1) {
		wait_for_irq(1); // wait for a keypress

		temp = convert(inportb(0x60)); /* grab & convert */	
	
		if (temp != 0){ // key was a real one
			if(temp < KEY_F1 || temp > KEY_F12) { // not a func-key
				handle_keypress(temp); // send it to io.c handler
			/* }else if(temp == KEY_F1){ // console list (it creates a bug with store() for now)
				lc_cls(); // clear screen
				out_string("Console\t:User name\n"); // tell them how we print it
				console_device_control_t *dev_control = malloc(sizeof(console_device_control_t)); // setup the struct for requesting a console list
				struct vcon_list *vc_list = virt_alloc((sizeof(struct vcon_list)) * 20); // console list is dumped into here
				int a,i;
				dev_control->function = console_control_list; // we want list mode
				dev_control->id = 0; // only device we handle
				dev_control->value = 0; // start at the beginning
				struct ipc_mesg ipc_out = { .to = console_ipc, .message = CODE_console_device_control,
					.copy_data = dev_control, .copy_length = sizeof(console_device_control_t) }; // tell them we are sending a dev_control
				struct ipc_mesg ipc_in = { .copy_data = &a, .copy_length = sizeof(int),
					.map_data = vc_list, .map_length = (sizeof(struct vcon_list)) * 20 }; // (the list, and its length)
				send_ipc(&ipc_out, &ipc_in); // and wait for the list to be returned
				if(ipc_in.message != VC_dev_control_list){
					a = 0; // (console sent us something else meanwhile)
				}
				for(i=0;i<a;i++){ // go through each in vc_list
					snprintf(buff,sizeof(buff),"%i\t:%s\n",vc_list[i].id,vc_list[i].uname); // print out in pre-defined format
					out_string(buff); // print it now
				}
				virt_free(vc_list, (sizeof(struct vcon_list)) * 20); // save some memory
				free(dev_control); // save some memory
			*/
			}else if(temp == KEY_F2){ // changes UP a console
				// console++
				console_device_control_t *dev_control = malloc(sizeof(console_device_control_t)); // the other thing that uses dev_control
				dev_control->function = console_control_change; // but this time we are changing vc's not listing them
				dev_control->id = 0; // only device
				if(lconsole_status.last_id < 0){ // currently drawing something not from "console"
					dev_control->value = 0; // start at vc 0
					lconsole_status.last_id = 0; // set the last console to 0
				}else{ // currently drawing a vc from "console"
					lconsole_status.last_id++; // next console
					dev_control->value = lconsole_status.last_id; // and request it
				}
				printf_bochs("dev_control->value = %i\n", (int)dev_control->value);
				post_ipc(console_ipc,CODE_console_device_control,dev_control,sizeof(console_device_control_t),NULL,0); // tell console of our plans to change
				free(dev_control); // save some memory
			}else if(temp == KEY_F1){ // stole F1 for now
				console_device_control_t *dev_control = malloc(sizeof(console_device_control_t)); // the other thing that uses dev_control
				dev_control->function = console_control_change; // but this time we are changing vc's not listing them
				dev_control->id = 0; // only device
				if(!(lconsole_status.last_id > 0)){ // either not a vcon or vcon 0 either way get vcon 0
					dev_control->value = 0; // start at vc 0
					lconsole_status.last_id = 0; // set the last console to 0
				}else{ // currently drawing a vc from "console"
					lconsole_status.last_id--; // prev console
					dev_control->value = lconsole_status.last_id; // and request it
				}
				post_ipc(console_ipc,CODE_console_device_control,dev_control,sizeof(console_device_control_t),NULL,0); // tell console of our plans to change
				free(dev_control); // save some memory
			}
		}
	}
}
