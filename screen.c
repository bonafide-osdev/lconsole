#define OUT_SCREEN 1

#include "os.h"
#include "vmlayout.h"
#include "string.h"
#include "types.h"
#include "io.h"
#include "malloc.h"
#include "threads.h"

#include "console/console.h"

#include "diag.h"
#include "screen.h"

#define CUR_LOC (screen + (scr.xpos + scr.ypos * MAX_X) * 2)

extern struct lconsole_s {
	int vcon_id;
	int last_id;
	size_2d size;
	char *buffer;
} lconsole_status;

extern pid_t console_ipc;

#ifdef OUT_SCREEN
static volatile unsigned char *screen;
struct
{
	int xpos, ypos;
	int attrib;
} scr;

static void scroll(void);
static void mov_csr(void);
#endif

int screen_init(void) {
#ifdef OUT_SCREEN
	grab_ioports(0x03D4, 1);
	grab_ioports(0xe9, 1);
	// First of all get the screen into our address space
	screen = (unsigned char *)grab_physical(0xB8000, MAX_X*MAX_Y*2);
	if (screen == NULL) {
		// Someone else has the screen: only the debug port gets output
		return -1;
	}
	printf_bochs("got screen = 0x%x\n", (unsigned)screen);
	
	// No need to clear the screen! We can call find_mark instead
	// (which will make the text carry on from where the kernel last wrote)
	// or even better clear the screen and overwrite everything (that way we know the state of the screen)
	lc_cls();
	
	scr.attrib = 7;
	
	mov_csr();
	return 0;
#endif
}

void lc_cls(void)
{
#ifdef OUT_SCREEN
	if (screen != NULL)
		memsetw((void *)screen, 0x720, MAX_Y*MAX_X);
	setxy(0,0);
#endif
}

static void writech(unsigned char c) {
#ifdef OUT_SCREEN
	if (screen == NULL)
		goto no_screen;
	switch(c) {
	case '\n':
		*CUR_LOC = 0; // Remove the mark
		scr.ypos++;
		scr.xpos = 0;
		break;
	case '\t':
		// Old code:
		//*CUR_LOC = 0; // Remove the mark
		//scr.xpos = (scr.xpos + 8) & ~(8 - 1);
		// New code:
		do
		{
			*CUR_LOC = 255;
			scr.xpos++;
		} while (scr.xpos % 8 && scr.xpos < MAX_X);
		break;
	case '\b':
		if (!scr.xpos) {
			if (scr.ypos)
			{
				// to the end of the line above (the last column, after the decrement)
				scr.xpos = MAX_X;
				scr.ypos--;
			}
			else
			{
				break;
			}
		}
		if (*(CUR_LOC - 2) != 255)
		{
			scr.xpos--;
			*CUR_LOC = 0;
		}
		else
		{
			do
			{
				scr.xpos--;
				*CUR_LOC = 0;
			} while (*(CUR_LOC - 2) == 255 && scr.xpos % 8);
		}
		break;
	case '\0':
		break;
	default:
		*CUR_LOC = c;
		*(CUR_LOC + 1) = scr.attrib;
		scr.xpos++;
		break;
	}
	if (scr.xpos >= MAX_X) {
		// Wrap on the screen only: the debug port gets just what was printed
		scr.ypos++;
		scr.xpos = 0;
	}
	scroll();

no_screen:
#endif

#ifdef OUT_BOCHS
	outportb(0xe9, c);
#endif
}

void out_string(const char *string){
	while(*string){
		writech(*string);
		string++;
	}
}

void out(console_phys_print_t* print) {
	int i;
	for(i=0;i<print->length;i++){
		if(print->data[i] != '\0'){
			writech(print->data[i]);
			mov_csr();
		}
	}
	// tell console where the cursor is now
	console_cursor_update_t ccu;
	int x, y;
	getxy(&x, &y);
	ccu.did = 0;
	ccu.loc.x = (u32)x;
	ccu.loc.y = (u32)y;
	post_ipc(console_ipc,VC_dev_move_cur,&ccu,sizeof(ccu),NULL, 0);
}

void reload(void){
	u32 x,y;
	if (screen == NULL || lconsole_status.buffer == NULL)
		return;
	for(y=0;y<lconsole_status.size.y && y < MAX_Y;y++){
		for(x=0;x<lconsole_status.size.x && x < MAX_X;x++){
			// Each screen cell is a character and its attribute (a tab is a space)
			char ch = lconsole_status.buffer[y * lconsole_status.size.x + x];
			screen[(y * MAX_X + x) * 2] = (ch == '\t') ? ' ' : ch;
			screen[(y * MAX_X + x) * 2 + 1] = scr.attrib;
		}
	}
}

void store(void){
	u32 x,y;
	if (screen == NULL || lconsole_status.buffer == NULL)
		return;
	for(y=0;y<lconsole_status.size.y && y < MAX_Y;y++){
		for(x=0;x<lconsole_status.size.x && x < MAX_X;x++){
			lconsole_status.buffer[y * lconsole_status.size.x + x]  = screen[(y * MAX_X + x) * 2];
		}
	}
}

void get_attrib(char *attrib) {
	*attrib = scr.attrib;
}

void set_attrib(char attrib) {
	scr.attrib = attrib;
}

void getxy(int *x, int *y) {
	*x = scr.xpos;
	*y = scr.ypos;
}

void setxy(int x, int y) {
	// Keep the cursor on the screen (a console can be bigger than it)
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x >= MAX_X) x = MAX_X - 1;
	if (y >= MAX_Y) y = MAX_Y - 1;
	scr.xpos = x;
	scr.ypos = y;
	mov_csr();
}

/////////////////////////////////////////////////////////////////////////

static void scroll(void)
{
	unsigned char *src;
	
	src = (unsigned char *)(screen + (MAX_X * 2));	// line 2
	// If ypos is very high, this will scroll the right number of times
	while (scr.ypos >= MAX_Y) {
		/* copy up */
		memcpy((void *)screen, src, (MAX_Y - 1) * MAX_X * 2);
		
		/* blank the bottom */
		memsetw((unsigned char *)(screen + (MAX_Y - 1) * MAX_X * 2), 0x720, MAX_X);
		
		/* and move to it */
		scr.ypos -= 1;
	}
}

static void mov_csr(void)
{
	unsigned short int offset;
	
	if (screen == NULL)
		return;
	
	offset = scr.xpos + scr.ypos * MAX_X;
	
	outportb(0x03D4 + 0, 14);	/* MSB of offset to CRTC reg 14 */
	outportb(0x03D4 + 1, offset >> 8);
	outportb(0x03D4 + 0, 15);	/* LSB of offset to CRTC reg 15 */
	outportb(0x03D4 + 1, offset);
}
