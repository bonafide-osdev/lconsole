#include "types.h"
#include "console/console.h"
#include "malloc.h"
#include "os.h"

#include "screen.h"
#include "keyb.h"
#include "lc_io.h"

extern thread_num console_ipc;

struct lconsole_s {
	int vcon_id;
	int last_id;
	size_2d size;
	char *buffer;
} lconsole_status;

void handle_keypress(unsigned char k){ // decides what to do with keypresses
	if(lconsole_status.vcon_id >= 0){ // we are connected to vconsole atm
		console_keypress_t *kp = malloc(sizeof(console_keypress_t)); // create a new keypress struct for sending
		kp->did = 0; // local console is only 1 device atm
		kp->key = k; // copy in the key
		send_ipc(console_ipc , CODE_keypress , kp , sizeof(console_keypress_t) , NULL , 0); // send console the new key
		free(kp); // free the data (save memory)
	}else{
		// deal with it internally (not atm)
	}
}
