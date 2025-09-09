#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <dirent.h>

#include "builtins.h"

#include <signal.h>
#include <sys/errno.h>

int echo(char*[]);
int undefined(char *[]);

builtin_pair builtins_table[]={
	{"exit",	&lexit},
	{"lecho",	&echo},
	{"lcd",		&lcd},
	{"lkill",	&lkill},
	{"lls",		&lls},
	{NULL,NULL}
};

int echo(char * argv[]) {
	int i =1;
	if (argv[i]) printf("%s", argv[i++]);
	while  (argv[i])
		printf(" %s", argv[i++]);

	printf("\n");
	fflush(stdout);
	return 0;
}

int undefined(char * argv[]) {
	fprintf(stderr, "Command %s undefined.\n", argv[0]);
	return BUILTIN_ERROR;
}

int run_builtin(char *func, char *argv[]) {
	int i = 0;
	while(builtins_table[i].name != NULL) {
		if (strcmp(func, builtins_table[i].name) == 0) return builtins_table[i].fun(argv);
		i++;
	}
	return 1;
}

int lexit(char *argv[]) {
	if(argv[1] != NULL) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(exit));
		return -1;
	}
	exit(0);
}

int lcd(char *argv[]) {
	if(argv[2] != NULL) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lcd));
		return -1;
	}
	char *path;
	if(argv[1] == NULL) path = getenv("HOME");
	else path = argv[1];

//	write(STDOUT_FILENO,  path, sizeof(path) - 1);
	if (chdir(path) != 0) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lcd));
		return -1;
	}
	return 0;
}

int lkill(char *argv[]) {
	long signal = SIGTERM;
	long pid;

	if (argv[1] == NULL || (argv[1][0] == '-' && argv[2] == NULL)) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lkill));
		return -1;
	}

	char *end;
	if (argv[1][0] == '-') {
		errno = 0;
		signal = strtol(&argv[1][1], &end, 10);
		if(*end != '\n' && errno != 0) {
			fprintf(stderr, "%s", BUILTIN_ERROR_STR(lkill));
			return -1;
		}
	}
	errno = 0;
	pid = strtol(argv[2], &end, 10);
	if(*end != '\n' && errno != 0) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lkill));
		return -1;
	}

	if (kill(pid, signal) != 0) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lkill));
		return -1;
	}
	return 0;
}

int lls(char *argv[]){
	if(argv[1] != NULL) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lls));
		return -1;
	}
	DIR *dir = opendir(".");
	if (dir == NULL) {
		fprintf(stderr, "%s", BUILTIN_ERROR_STR(lls));
		return -1;
	}

	struct dirent *directory = readdir(dir);
	while(directory != NULL) {
		if(directory->d_name[0] != '.') {
			fprintf(stdout, "%s\n", directory->d_name);

		}
		directory = readdir(dir);
	}
	fflush(stdout);
	closedir(dir);
	return 0;
}

