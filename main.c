#include "os.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "console/console.h"
#include "stdio.h"
#include "string.h"

#include "screen.h"
#include "keyb.h"
#include "lc_io.h"

pid_t console_ipc = INVALID_PID;

extern struct lconsole_s {
	int vcon_id;
	int last_id;
	size_2d size;
	char *buffer;
} lconsole_status;

#define BUFFER_SIZE 1024

// runs everything
void entry(void) {
	/* someone fix the ipc names! :-) */
	set_ipc_name("lconsole"); // dont really need to but we do anyways

	char* buffer = (char*)malloc(BUFFER_SIZE); // data from receive_ipc
	
	console_device_register_t *vc_device = malloc(sizeof(console_device_register_t)); // we are gonna register a new device with "console" now
	
	while (console_ipc == INVALID_PID) { // wait till we find console first
		console_ipc = find_ipc_name("console"); // search
		yield(); // && wait
	} // we're out

	vc_device->max_size.x = 80;
	vc_device->max_size.y = 25; // 80x25 is default its possible to change but i dont care (you change it you fix it)
	vc_device->id = 0; // no other consoles are controlled by this driver

	post_ipc(console_ipc , CODE_console_device_register , vc_device , sizeof(*vc_device) , NULL , 0); // tell console we are gonna handle a console from now on

	// alright so now console knows about us we can start handling vc's
	// first we need a screen
	screen_init(); // setup the screen data (grabs the physical memory and calls lc_cls())
	lconsole_status.last_id = lconsole_status.vcon_id = -1; // no console connected
	
	create_thread(keyb_main,8192,""); // create the keyboard handler
	
	// message handling loop
	while(1) {
		struct ipc_mesg ipc_in = { .to = INVALID_PID, .copy_data = buffer, .copy_length = BUFFER_SIZE };
		receive_ipc(&ipc_in);
		pid_t sender = ipc_in.to;
		
		switch(ipc_in.message) { // check the code
			case CODE_connect_console:
			{
				console_device_control_t connect;
				connect.function = console_control_change;
				connect.id = 0;
				connect.value = *((u32*)buffer);
				lconsole_status.last_id = connect.value;
				post_ipc(console_ipc, CODE_console_device_control, &connect, sizeof(connect), NULL, 0);
				break;
			}
			case CODE_phys_print:; // console tells us to print
				if (sender != console_ipc)		// only console can do this
				{
					break;
				}
				console_phys_print_t* print_do = (console_phys_print_t*)buffer; // translate the buffer into something we can use for printing
				out( print_do ); // print from print_do->buffer
				break;
			case VC_dev_control_change:; // console says switch vc's
				if (sender != console_ipc)		// only console can do this
				{
					break;
				}
				console_device_change_t* dev_control = (console_device_change_t *)buffer; // translate the buffer to a control struct
				if(dev_control->size.x == 0 && dev_control->size.y == 0){ // we have just been disconnected (free the buffer and return to lconsole_status.vcon_id == -1
					// forcing disconnect
					store(); // quickly save the data back into the screen buffer for them
					lc_cls(); // clear screen
					if(lconsole_status.buffer != NULL) // free our side of the buffer
						virt_free(lconsole_status.buffer, lconsole_status.size.x * lconsole_status.size.y);
					lconsole_status.buffer = NULL;
					lconsole_status.vcon_id = -1; // back to no vcon connected
					lconsole_status.size = dev_control->size; // size = 0x0 (ie nothing)
				}else{ // its a real vconsole
					lc_cls(); // clear screen
					lconsole_status.vcon_id = dev_control->id; // set the vconsole id
					lconsole_status.size = dev_control->size; // set the size (its of the buffer , so we can read from it correctly)
					lconsole_status.buffer = virt_alloc(lconsole_status.size.x * lconsole_status.size.y); // allocate memory for the buffer
					struct ipc_mesg screen = { .to = console_ipc, .map_data = lconsole_status.buffer,
						.map_length = lconsole_status.size.x * lconsole_status.size.y };
					receive_ipc(&screen); // wait for the buffer to get sent our way
					reload(); // prints as much of the vcon as possible onto the screen
					setxy(dev_control->curr.x,dev_control->curr.y); // move the cursor the right place (virtually)
				}
				break;
			case CODE_move_cursor:;
				if (sender != console_ipc)		// only console can do this
				{
					break;
				}
				console_cursor_update_t* ccu = (console_cursor_update_t*)buffer; // the new location
				setxy(ccu->loc.x,ccu->loc.y);
				post_ipc(console_ipc,VC_dev_move_cur,ccu,sizeof(console_cursor_update_t),NULL, 0);
				break;
			default:
				break; // wtf (unkown IPC probably should wack "console" for this)
		}
	}
}
