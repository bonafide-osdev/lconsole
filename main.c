#include "os.h"
#include "diag.h"
#include "types.h"
#include "io.h"
#include "threads.h"
#include "malloc.h"
#include "screen.h"
#include "keyb.h"

thread_num console_ipc = { INVALID_PID , INVALID_TID };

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
	out("lconsole is a GO\n");
	
	create_thread(keyb_main,1024,"");
	
	while(1) {
		receive_ipc_from(console_ipc, &code, buffer, BUFFER_SIZE, NULL, 0); // ignore everything != console
		
		switch(code) {
			case CODE_console_print:;
				console_print_t* printmsg = (console_print_t*)buffer;
				if (printmsg->data_length < BUFFER_SIZE - sizeof(console_print_t))
					printmsg->data[printmsg->data_length] = '\0';
				else
					buffer[BUFFER_SIZE - 1] = '\0';
				out( printmsg->data );
			default:
				break;
		}
	}
}
