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

extern thread_num console_ipc;

extern struct lconsole_s {
	int vcon_id;
	size_2d size;
	char *buffer;
} lconsole_status;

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
	char buff[80];
	grab_ioports(0x60, 1);
	
	while(1) {
		wait_for_irq(1);
		
		temp = convert(inportb(0x60)); /* grab & convert */
		
		if (temp != 0){
			if(temp < KEY_F1 || temp > KEY_F12) { // not a function key
				handle_keypress(temp);
			}else if(temp == KEY_F1){ // console list
				lc_cls();
				out_string("Console\t:User name\n");
				console_device_control_t *dev_control = malloc(sizeof(console_device_control_t));
				struct vcon_list *vc_list = virt_alloc((sizeof(struct vcon_list)) * 20);
				int a,i;
				dev_control->function = console_control_list;
				dev_control->id = 0;
				dev_control->value = 0; // start at the beginning
				send_ipc(console_ipc,CODE_console_device_control,dev_control,sizeof(console_device_control_t),NULL,0);
				receive_ipc_from_code(console_ipc,VC_dev_control_list,&a , sizeof(int), vc_list , (sizeof(struct vcon_list)) * 20);
				for(i=0;i<a;i++){
					snprintf(buff,sizeof(buff),"%i\t:%s\n",vc_list[i].id,vc_list[i].uname);
					out_string(buff);
				}
				virt_free(vc_list, (sizeof(struct vcon_list)) * 20);
				free(dev_control);
			}else if(temp == KEY_F2){
				// console++
				console_device_control_t *dev_control = malloc(sizeof(console_device_control_t));
				dev_control->function = console_control_change;
				dev_control->id = 0; // only device
				if(lconsole_status.vcon_id < 0){
					dev_control->value = 0;
				}else{
					dev_control->value = lconsole_status.vcon_id + 1;
				}
				send_ipc(console_ipc,CODE_console_device_control,dev_control,sizeof(console_device_control_t),NULL,0);
				free(dev_control);
			}
		}
	}
}
