#include "types.h"
#include "console.h"
#include "malloc.h"
#include "os.h"

#include "screen.h"
#include "keyb.h"
#include "lc_io.h"

extern thread_num console_ipc;

struct lconsole_s {
	int vcon_id;
	size_2d size;
	char *buffer;
} lconsole_status;

void handle_keypress(unsigned char k){ // decides what to do with keypresses
	if(lconsole_status.vcon_id >= 0){
		console_keypress_t *kp = malloc(sizeof(console_keypress_t));
		kp->did = 0; // local console is only 1 device atm
		kp->key = k; // copy in the key
		send_ipc(console_ipc , CODE_keypress , kp , sizeof(console_keypress_t) , NULL , 0);
		free(kp);
	}else{
		// deal with it internally
	}
}
