#include "os.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "console.h"

#include "screen.h"
#include "keyb.h"
#include "lc_io.h"

thread_num console_ipc = { INVALID_PID , INVALID_TID };

extern struct lconsole_s {
	int vcon_id;
	size_2d size;
	char *buffer;
} lconsole_status;

#define BUFFER_SIZE 1024

void entry(void) {
	/* someone fix the ipc names! :-) */
	set_ipc_name("lconsole");
	
	u32 code;
	char* buffer = (char*)malloc(BUFFER_SIZE);
	
	console_device_register_t *vc_device = malloc(sizeof(console_device_register_t));
	
	while (console_ipc.pid == INVALID_PID) {
		console_ipc = find_ipc_name("console");
		i_give_up();
	}

	vc_device->max_size.x = 80;
	vc_device->max_size.y = 25; // 80x25 is default its possible to change but i dont care (you change it you fix it)
	vc_device->id = 0; // no other consoles are controlled by this driver

	send_ipc(console_ipc , CODE_console_device_register , vc_device , sizeof(*vc_device) , NULL , 0); // tell console we are gonna handle a console from now on

	// alright so now console knows about us we can start handling vc's
	// first we need a screen
	screen_init();
	lc_cls();
	lconsole_status.vcon_id = -1; // no console connected
	
	create_thread(keyb_main,1024,"");
	
	while(1) {
		receive_ipc_from(console_ipc, &code, buffer, BUFFER_SIZE, NULL, 0); // ignore everything != console
		
		switch(code) {
			case CODE_phys_print:;
				console_phys_print_t* print_do = (console_phys_print_t*)buffer;
				out( print_do->start );
				break;
			case CODE_console_device_control:;
				console_device_change_t* dev_control = (console_device_change_t *)buffer;
				if(dev_control->size.x == 0 && dev_control->size.y == 0){
					// forcing disconnect
					lc_cls(); // clear screen
					if(lconsole_status.buffer != NULL)
						virt_free(lconsole_status.buffer, lconsole_status.size.x * lconsole_status.size.y);
					lconsole_status.buffer = NULL;
					lconsole_status.vcon_id = -1; // back to no vcon connected
					lconsole_status.size = dev_control->size;
				}else{
					lc_cls(); // clear screen
					lconsole_status.vcon_id = dev_control->id;
					lconsole_status.size = dev_control->size;
					lconsole_status.buffer = virt_alloc(lconsole_status.size.x * lconsole_status.size.y);
					receive_ipc_from(console_ipc, &code, NULL , 0 , lconsole_status.buffer , lconsole_status.size.x * lconsole_status.size.y);
					out( (size_2d){ 0 , 0 } ); // print the buffer to screen (will need work)
				}
				break;
			default:
				break; // wtf (unkown IPC probably should wack "console" for this)
		}
	}
}
