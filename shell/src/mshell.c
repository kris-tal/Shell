#include <builtins.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>

#include "config.h"
#include "siparse.h"

#define BUF_SIZE MAX_LINE_LENGTH

void file_errors(const int ern, const redir *r) {
	char error_message[MAX_LINE_LENGTH];
	if(ern == ENOENT) {
		const int s = sprintf(error_message, "%s: no such file or directory\n", r->filename);
		error_message[s] = '\0';
	}
	else if (ern == EACCES) {
		const int s = sprintf(error_message, "%s: permission denied\n", r->filename);
		error_message[s] = '\0';
	}
	fprintf(stderr, "%s", error_message);
	exit(EXIT_FAILURE);
}


void redirect(const command *cmd) {
	if(cmd->redirs == NULL) return;
	const redirseq *redirs[2];
	redirs[0] = cmd->redirs;
	redirs[1] = redirs[0]->next;

	int redir_nr = 2;
	if(redirs[0] == redirs[1]) redir_nr = 1;
	mode_t mode = S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH;
	for(int i = 0; i < redir_nr; i++) {
		const redir *r = redirs[i]->r;
		if(IS_RIN(r->flags)) {
			int fd = open(r->filename, O_RDONLY, mode);
			if(fd == -1) {
				const int ern = errno;
				file_errors(ern, r);
			}
			if (dup2(fd, STDIN_FILENO) == -1) {
				close(fd);
				exit(EXIT_FAILURE);
			}
			close(fd);
		}
		else if(IS_ROUT(r->flags)) {
			int fd = open(r->filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if(fd == -1) {
				const int ern = errno;
				file_errors(ern, r);
			}
			if (dup2(fd, STDOUT_FILENO) == -1) {
				close(fd);
				exit(EXIT_FAILURE);
			}
			close(fd);
		}
		else if(IS_RAPPEND(r->flags)) {
			int fd = open(r->filename, O_WRONLY | O_CREAT | O_APPEND, 0644);
			if(fd == -1) {
				const int ern = errno;
				file_errors(ern, r);
			}
			if (dup2(fd, STDOUT_FILENO) == -1) {
				close(fd);
				exit(EXIT_FAILURE);
			}
			close(fd);
		}
	}
}

int count_pipelines(const pipelineseq *cmds) {	//z tego mozna zrobic template
	int result = 1;
	const pipelineseq *begin = cmds;

	if(begin == NULL) return result;
	const pipelineseq *next = begin->next;
	while(next != begin) {
		next = next->next;
		result++;
	}
	return result;
}

int count_cmds(const commandseq *cmds) {
	int result = 1;
	const commandseq *begin = cmds;

	if(begin == NULL) return result;
	const commandseq *next = begin->next;
	while(next != begin) {
		next = next->next;
		result++;
	}
	return result;
}

int count_args(const command *com) {
	int result = 1;
	const argseq *begin = com->args;

	if(begin == NULL) return result;
	const argseq *next = begin->next;
	while(next != begin) {
		next = next->next;
		result++;
	}
	return result;
}

void fill_args(const command *com, char **args) {
	if (args == NULL || com->args == NULL) return;
	const argseq *begin = com->args;
	const argseq *next = begin->next;

	int index = 0;
	args[index] = begin->arg;
	index++;
	while(next != begin) {
		args[index] = next->arg;
		index++;
		next = next->next;
	}
}

int execute_command(const command *cmd, const int cmds_nr, int *prev_redirs, const int last, const int *child_pids) {
	if(cmd == NULL) {
		if(cmds_nr > 1) fprintf(stderr, "%s\n", SYNTAX_ERROR_STR);
		return -1;		//nie wiem co w takiej sytuacji
	}
	//fprintf(stdout, "executing command: %s\n", cmd->args[0].arg);

	const int counter = count_args(cmd);
	char **args = malloc((counter + 1) * sizeof(char*));
	fill_args(cmd, args);
	args[counter] = NULL;
	char *func = args[0];

	int redirs[2] = {-1, -1};

	if(pipe(redirs) == -1) {
		fprintf(stderr, "%s\n", SYNTAX_ERROR_STR);		//nie wiem czy ten error jest potrzebny
		exit(EXIT_FAILURE);
	}

	const int executed = run_builtin(func, args);
	int pid = -1;
	if(executed == 1) {
		pid = fork();
		if(pid == 0) {
			if(prev_redirs[0] != -1) {
				//fprintf(stdout, "!!\n");
				dup2(prev_redirs[0], STDIN_FILENO);
				close(prev_redirs[0]);
				close(prev_redirs[1]);
			}
			if(!last) {
				close(redirs[0]);
				dup2(redirs[1], STDOUT_FILENO);
				close(redirs[1]);
			}

			redirect(cmd);
			if(execvp(func, args) < 0) {
				char error_message[MAX_LINE_LENGTH];
				if(errno == ENOENT) {
					const int s = sprintf(error_message, "%s: no such file or directory\n", args[0]);
					error_message[s] = '\0';
				}
				else if (errno == EACCES) {
					const int s = sprintf(error_message, "%s: permission denied\n", args[0]);
					error_message[s] = '\0';
				}
				else {
					const int s = sprintf(error_message, "%s: exec error\n", args[0]);
					error_message[s] = '\0';

				}
				fprintf(stderr, "%s", error_message);
				exit(EXEC_FAILURE);
			}
		}
		else {
			//fprintf(stdout, "in_redir: %d\n", prev_redirs[0]);
			//fprintf(stdout, "out_redir: %d\n", prev_redirs[1]);

			//for(int i = 0; i < cmds_nr; i++)  if(child_pids[i] != -1) waitpid(child_pids[i], &status, 0);
		}
	}
	prev_redirs[0] = redirs[0];
	prev_redirs[1] = redirs[1];
	free(args);
	return pid;
}

void execute_pipeline(const pipeline *pip) {
	if(pip == NULL) return;	//nie wiem co w takiej sytuacji
	const int cmds_nr = count_cmds(pip->commands);
	//fprintf(stdout, "commands: %d\n", cmds_nr);

	const commandseq *cmds = pip->commands;
	const commandseq *begin = cmds;
	if(begin == NULL) return;

	int child_pids[cmds_nr];
	int prev_redir[2] = {-1, -1};
	int i = 1;
	int status;
	child_pids[0] = execute_command(begin->com, cmds_nr, prev_redir, i == cmds_nr, child_pids);
	waitpid(child_pids[0], &status, 0);
	const commandseq *next = begin->next;
	while(next != begin) {
		i++;
		child_pids[i - 1] = execute_command(next->com, cmds_nr, prev_redir, i == cmds_nr, child_pids);
		//fprintf(stdout, "command: %d\n", i);
		if(child_pids[i - 1] != -1) waitpid(child_pids[i - 1], &status, 0);
		next = next->next;
	}
}

void execute_pipelineseq(const pipelineseq *pips) {
	const int pipelines_nr = count_pipelines(pips);
	//fprintf(stdout, "pipelines: %d\n", pipelines_nr);

	const pipelineseq *begin = pips;
	if(begin == NULL) return;
	execute_pipeline(begin->pipeline);
	const pipelineseq *next = begin->next;

	while(next != begin) {
		//fprintf(stdout, "!!\n");
		execute_pipeline(next->pipeline);
		next = next->next;
	}
}

int main(int argc, char *argv[]) {
	const pipelineseq *ln = NULL;
	//const command *com = NULL;

	char buf[BUF_SIZE];
	char buf_line[BUF_SIZE];
	int buf_size = 0;
	int too_long = 0;
	const int isatty_flag = isatty(STDIN_FILENO);

	while(1) {
		if(isatty_flag && !too_long) write(STDOUT_FILENO, PROMPT_STR, sizeof(PROMPT_STR) - 1);	//fprintf(stdout, "%s", PROMPT_STR);

		if(buf_size == 0) buf_size = read(STDIN_FILENO, buf, BUF_SIZE);
		else {
			buf_size += read(STDIN_FILENO, buf + buf_size, BUF_SIZE - buf_size);
		}
		if(buf_size == 0) {
			break;
		}
		if(buf_size < 0) fprintf(stderr, "%s\n", SYNTAX_ERROR_STR);

		int i = buf_size;;
		const char *pos = strchr(buf, '\n');
		if(pos != NULL) i = pos - buf;
		if(i < buf_size) {
			for(int j = 0; j < i; j++) buf_line[j] = buf[j];
			buf_line[i] = '\0';

			ln = parseline(buf_line);

			i++;
			for(int j = 0; j < buf_size - i; j++) buf[j] = buf[j + i];
			buf_size -= i;
			if(too_long) {
				too_long = 0;
				continue;
			}
		}
		else {
			if(buf_size >= BUF_SIZE - 1) {
				if(too_long == 0) fprintf(stderr, "%s\n", SYNTAX_ERROR_STR);
				too_long = 1;
				buf_size = 0;
			}
			continue;
		}

		if(ln == NULL) {
			fprintf(stderr, "%s\n", SYNTAX_ERROR_STR);
			continue;
		}
		execute_pipelineseq(ln);
	}

	return 0;
}
