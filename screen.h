#ifndef __SCREEN_H 
#define __SCREEN_H

#define MAX_Y 25
#define MAX_X 80

void lc_cls(void);
int screen_init(void);
void out(console_phys_print_t* print);
void out_string(const char *string);
void save(void);
void reload(void);

void get_attrib(char *);
void set_attrib(char);
void getxy(int *, int *);
void setxy(int, int);
void mov_csr(void);

#endif
