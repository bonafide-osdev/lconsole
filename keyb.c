#include "os.h"
#include "diag.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "keyb.h"

#define KEYB_BUF_SIZE 64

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

/* thanks to Chris Giese for the queue stuff :-)
	http://my.execpc.com/~geezer */
typedef struct	/* circular queue */
{
	unsigned char *data;
	unsigned size, in_ptr, out_ptr;
} queue_t;

static unsigned char buf[KEYB_BUF_SIZE];
static queue_t kbd_queue =
{
	buf,		/* .data */
	KEYB_BUF_SIZE,	/* .size */
	0, 0		/* .in_ptr, .out_ptr */
};

/*****************************************************************************
returns 0 and sets 'data' if byte available,
else returns -1
*****************************************************************************/
static int __attribute__((unused)) deq(queue_t *q, unsigned char *data)
{
/* if out_ptr reaches in_ptr, the queue is empty */
	if(q->out_ptr == q->in_ptr)
		return -1;
	*data = q->data[q->out_ptr++];
	if(q->out_ptr >= q->size)
		q->out_ptr = 0;
	return 0;
}
/*****************************************************************************
returns 0 if byte stored in queue,
else returns -1 if queue is full
*****************************************************************************/
static int inq(queue_t *q, unsigned char data)
{
	unsigned i;

	i = q->in_ptr + 1;
	if(i >= q->size)
		i = 0;
/* if in_ptr reaches out_ptr, the queue is full */
	if(i == q->out_ptr)
		return -1;
	q->data[q->in_ptr] = data;
	q->in_ptr = i;
	return 0;
}

static const unsigned char l_map[] = {
	0, 0x1B,
	'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
	'\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
	'\n', 0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'',
	'`', '\\', '#', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
	0, 0, 0, ' ', 0, 
	KEY_F1,	KEY_F2,	KEY_F3,	KEY_F4,	KEY_F5,KEY_F6,	KEY_F7,	KEY_F8,	KEY_F9,	KEY_F10,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, '\\', KEY_F11, KEY_F12 };
static const unsigned char u_map[] = { // Shifted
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

static void reboot(void)
{
	printf("Don't have a proper CAD handler yet...\n");
}

static void do_vc_switch(int tmp)
{
	int vc;
	if((tmp >= KEY_F1 && tmp <= KEY_F10) || (tmp >= KEY_F11 && tmp <= KEY_F12)) {
		vc = tmp - KEY_F1;
		send_ipc(get_console(), 2, &vc, sizeof(int), NULL, 0);
	}
}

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

	if(status.alted && status.ctrled && key == DEL) {
		reboot();
	}

	if (status.shifted)
		temp = u_map[key];
	else
		temp = l_map[key];
	
	if(((temp >= KEY_F1 && temp <= KEY_F10) 
			|| (temp >= KEY_F11 && temp <= KEY_F12))) {
		do_vc_switch(temp);
		return 0;
	}
	return temp;
}

void keyb_main(void) {
	u8 temp;
		
	grab_ioports(0x60, 1);
	
	while(1) {
		wait_for_irq(1);
		
		temp = convert(inportb(0x60)); /* grab & convert */
		
		if (temp != 0) {
			inq(&kbd_queue, temp);
		}
	}
}
