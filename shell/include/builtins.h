#ifndef _BUILTINS_H_
#define _BUILTINS_H_

#define BUILTIN_ERROR 2
#define BUILTIN_ERROR_STR(err_name) "Builtin " #err_name " error.\n"

typedef struct {
	char* name;
	int (*fun)(char**); 
} builtin_pair;

extern builtin_pair builtins_table[];

int run_builtin(char*, char**);
int lexit(char**);
int lkill(char**);
int lcd(char**);
int lls(char**);

#endif /* !_BUILTINS_H_ */
