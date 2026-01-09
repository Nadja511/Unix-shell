#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/utsname.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_CHARS 4096
#define MAX_TOKENS 25
#define MAX_PROMPT 8
#define MAX_PATH 256
#define MAX_PROC 256
#define MAX_NAME 256

char line[MAX_CHARS];
char* tokens[MAX_TOKENS];
char prompt[MAX_PROMPT];
char line1[MAX_CHARS];
char proc_path[MAX_PATH];
char input[MAX_NAME];
char output[MAX_NAME];

int background = 0;
int rd_in = 0;
int rd_out = 0;
int debug_level = 0;
int status = 0;

void execute_pipes(int token_count);

struct Process{
	int pid;
	int ppid;
	char state;
	char name[MAX_NAME];
};

int cmp (const void* a, const void* b) {
	return ( *(int*)a - *(int*)b);
}

int proc_cmp (const void* a, const void* b) {
	const struct Process* a1 = (const struct Process *)a;	
	const struct Process* b1 = (const struct Process *)b;
	return a1->pid - b1->pid;
}

void handle_sigchld(int signum) {
	int pid, status1, serrno;
	serrno = errno;
	while (1) {
		pid = waitpid(WAIT_ANY, &status1, WNOHANG);
		if (pid < 0) {
			break;
		}
		if (pid == 0) {
			break;
		}
	}
	errno = serrno;
}

int tokenize(char* line) {
    int len = strlen(line);
    int flag = 1;
    int narekovaji1 = 0;
    int narekovaji2= 0;
    int token_count = 0;
    int comment = 1;
    for (int i = 0; i < len; i++) {
        if (line[i] == '#' && comment) {
           break;
        }
        if (line[i] == '"') {
            if (narekovaji1 == 0) narekovaji1++;
            else narekovaji1--;
        }
        if (line[i] == '\'') {
            if (narekovaji2 == 0) narekovaji2++;
            else narekovaji2--;
        }
   	//if (isspace(line[i]) && narekovaji1 > 0) flag = 1;
        if (flag == 1 && !isspace(line[i]) && line[i] != '"' && line[i] != '\'') {
            tokens[token_count] = &line[i];
            token_count++;
            flag = 0;
            comment = 0;
        }
        if (flag == 0 && isspace(line[i]) && narekovaji1 > 0) tokens[token_count] = &line[i];
        if ((isspace(line[i]) || line[i] == '"' || line[i] == '\'') && narekovaji1 == 0 && narekovaji2 == 0) {
            line[i] = '\0';
            flag = 1;
            comment = 1;
        }
    }
    
    return token_count;
}

void display(int token_count) {
       
        write(STDOUT_FILENO, "Input line: ", 12);
        write(STDOUT_FILENO, "\'", 1);
        write(STDOUT_FILENO, line1, strlen(line1)-1);
        write(STDOUT_FILENO, "\'", 1);
        write(STDOUT_FILENO, "\n", 1);

    	char input[20];
    	char output[20];
    	int bg = 0;
    	int out = 0;
    	int in = 0;
        for (int i = 0; i < token_count; i++) {
            char token[20];
            int len = sprintf(token, "Token %d: ", i);
            write(STDOUT_FILENO, token, len);
            write(STDOUT_FILENO, "\'", 1);
            write(STDOUT_FILENO, tokens[i], strlen(tokens[i]));
            write(STDOUT_FILENO, "\'", 1);
            write(STDOUT_FILENO, "\n", 1);
        }
        
        for (int i = token_count - 1; i >= 0; i--) {
            if (i == token_count - 1 && tokens[i][0] == '&') {
            	background++;
            	bg = 1;
            }
            if (tokens[i][0] == '>') {
            	if (bg && i == token_count - 2) {
            		strcpy(output, &tokens[i][1]);
            		out = 1;
            	}
            	else if (!bg && i == token_count - 1) {
            		strcpy(output, &tokens[i][1]);
            		out = 1;
            	}
            }
            if (tokens[i][0] == '<') {
            	if (bg && out && i == token_count - 3) {
            		strcpy(input, &tokens[i][1]);
            		in = 1;
            	}
            	else if (!bg && out && i == token_count - 2) {
            		strcpy(input, &tokens[i][1]);
            		in = 1;
            	}
            	else if (!bg && !out && i == token_count - 1) {
            		strcpy(input, &tokens[i][1]);
            		in = 1;
            	}
            }
        }
        
        
        if (in) {
		write(STDOUT_FILENO, "Input redirect: ", 16);
		write(STDOUT_FILENO, "\'", 1);
		write(STDOUT_FILENO, input, strlen(input));
		write(STDOUT_FILENO, "\'", 1);
		write(STDOUT_FILENO, "\n", 1);
        }
        
        if (out) {
		write(STDOUT_FILENO, "Output redirect: ", 17);
		write(STDOUT_FILENO, "\'", 1);
		write(STDOUT_FILENO, output, strlen(output));
		write(STDOUT_FILENO, "\'", 1);
		write(STDOUT_FILENO, "\n", 1);
        }
        
        if (bg) {
		write(STDOUT_FILENO, "Background: ", 12);
		char back[20];
		int bckg = sprintf(back, "%d", background);
		write(STDOUT_FILENO, back, bckg);
		write(STDOUT_FILENO, "\n", 1);
        }      
}

void execute_debug (int token_count) {
	if (debug_level > 0) {
		display(token_count);		
		write(STDOUT_FILENO, "Executing builtin 'debug' in foreground\n", 40);	
	}
	
	if (token_count > 1) {
		debug_level = atoi(tokens[1]);
	}
	else {
		char deb[20];
		int len = sprintf(deb, "%d\n", debug_level);
		write(STDOUT_FILENO, deb, len);
	}
}

void execute_status() {
	printf("%d\n", status);
}

void execute_prompt(int token_count) {
    if (token_count == 1) {
        printf("%s\n", prompt);
        //write(STDOUT_FILENO, prompt, strlen(prompt));
        //write(STDOUT_FILENO, "\n", 1);
        status = 0;
    } 
    else {
        if (strlen(tokens[1]) > 8) {
            status = 1;
        } 
        else {
            strcpy(prompt, tokens[1]);
            status = 0;
        }
    }
}

void execute_exit(int token_count) {
	if (token_count == 1) {
		exit(status);
	}
	else {
		exit(atoi(tokens[1]));
	}
}

void execute_help() {
    printf("Supported commands:\n");
    printf("> debug [level] - Set or display debug level\n");
    printf("> prompt [prompt_name] - Set or display the shell prompt\n");
    printf("> status - Display status of last command\n");
    printf("> exit [status] - Exit the shell with optional status\n");
    printf("> help - Display help message\n");
    status = 0;
}

void execute_rename(int token_count) {
	if (token_count != 3) {
		int err = errno;
		fflush(stdout);
		perror("rename");
		status = err;
		return;
	}
	if (rename(tokens[1], tokens[2]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("rename");
		status = err;
	}
}

void execute_unlink(int token_count) {
	if (token_count != 2) {
		int err = errno;
		fflush(stdout);
		perror("unlink");
		status = err;
		return;
	}
	if (unlink(tokens[1]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("unlink");
		status = err;
	}
}

void execute_remove(int token_count) {
	if (token_count != 2) {
		int err = errno;
		fflush(stdout);
		perror("remove");
		status = err;
		return;
	}
	if (remove(tokens[1]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("remove");
		status = err;
	}
}

void execute_linkhard(int token_count) {
	if (token_count != 3) {
		int err = errno;
		fflush(stdout);
		perror("linkhard");
		status = err;
		return;
	}
	if (link(tokens[1], tokens[2]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("linkhard");
		status = err;
	}
}

void execute_linksoft(int token_count) {
	if (token_count != 3) {
		int err = errno;
		fflush(stdout);
		perror("linksoft");
		status = err;
		return;
	}
	if (symlink(tokens[1], tokens[2]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("linksoft");
		status = err;
	}
}

void execute_linkread(int token_count) {
	if (token_count != 2) {
		int err = errno;
		fflush(stdout);
		perror("linkread");
		status = err;
		return;
	}
	
	char buf[MAX_CHARS];
	ssize_t len = readlink(tokens[1], buf, sizeof(buf) - 1);
	if (len != -1) {
		buf[len] = '\0';
		printf("%s\n", buf);
		status = 0;
	} 
	else {
		int err = errno;
		fflush(stdout);
		perror("linkread");
		status = err;
	}
}

void execute_linklist(int token_count) {
	if (token_count != 2) {
		int err = errno;
		fflush(stdout);
		perror("linklist");
		status = err;
		return;
	}
	
	struct stat file_stat;
	if (lstat(tokens[1], &file_stat) == -1) {
		int err = errno;
		fflush(stdout);
		perror("linklist");
		status = err;
		return;
	}
	
	DIR *dir;
	struct dirent *entry;
	dir = opendir(".");
	if (dir == NULL) {
		int err = errno;
		fflush(stdout);
		perror("linklist");
		status = err;
		return;
	}
	while ((entry = readdir(dir)) != NULL) {
		struct stat entry_stat;
		if (lstat(entry->d_name, &entry_stat) == -1) {
			int err = errno;
			fflush(stdout);
			perror("linklist");
			status = err;
			return;
		}
		if (entry_stat.st_ino == file_stat.st_ino) {
			printf("%s  ", entry->d_name);
		}
	}
	printf("\n");
	closedir(dir);
}

void execute_cpcat(int token_count) {
	int input = 0;
	int output = 0;
	
	if (token_count == 1) {
		input = STDIN_FILENO;
		output = STDOUT_FILENO;
	}
	else if (token_count == 2) {
		if (strcmp(tokens[1], "-") == 0) {
			input = STDIN_FILENO;
			output = STDOUT_FILENO;
		}
		else {
			if (!rd_in) {
				//fflush(stdout);
				input = open(tokens[1], O_RDONLY);
				//printf("%s\n", tokens[1]);
			}
			else {
				//fflush(stdout);
				input = open(&tokens[1][1], O_RDONLY);
				//printf("in: %s\n", &tokens[1][1]);
			}
			if (input == -1) {
				int err = errno;
				fflush(stderr);
				perror("cpcat");
				status = err;
			}
			output = STDOUT_FILENO;
		}	
	}
	else if (token_count == 3) {
		if (strcmp(tokens[1], "-") == 0) input = STDIN_FILENO;
		else {
			if (!rd_in) input = open(tokens[1], O_RDONLY);
			else input = open(&tokens[1][1], O_RDONLY);
			if (input == -1) {
				int err = errno;
				fflush(stdout);
				perror("cpcat");
				status = err;
			}
		}
		
		if (!rd_out) output = open(tokens[2], O_WRONLY | O_CREAT | O_TRUNC, 0777);
		else output = open(&tokens[2][1], O_WRONLY | O_CREAT | O_TRUNC, 0777);
		if (output == -1) {
			int err = errno;
			fflush(stdout);
			perror("cpcat");
			status = err;
		}
	}
	
	if (status == 0) {
		char buffer[MAX_CHARS];
		ssize_t bytes_read, bytes_written;
		while ((bytes_read = read(input, buffer, MAX_CHARS)) != 0) {
			fflush(stdout);
			bytes_written = write(output, buffer, bytes_read);
			if (bytes_written != bytes_read) {
				int err = errno;
				fflush(stdout);
				perror("cpcat");
				close(input);
				close(output);
				status = err;
			}
	    	}

		if (bytes_read == -1) {
			int err = errno;
			fflush(stdout);
			perror("cpcat");
			close(input);
			close(output);
			status = err;
		}

		if (input != STDIN_FILENO) close(input);
		if (output != STDOUT_FILENO) close(output);
		status = 0;
	}
}

void execute_dirch(int token_count) {
	if (token_count > 2) {
		int err = errno;
		fflush(stdout);
		perror("dirch");
		status = err;
		return;
	}
	if (token_count == 1) {
		chdir("/");
	} 
	else {
		if (chdir(tokens[1]) == -1) {
			int err = errno;
			fflush(stdout);
			perror("dirch");
			status = err;
		}
	}
}

void execute_dirwd(int token_count) {
	char cwd[MAX_CHARS/4];
	if (token_count > 2) {
		int err = errno;
		fflush(stdout);
		perror("dirwd");
		status = err;
		return;
	}
	if (getcwd(cwd, sizeof(cwd)) == NULL) {
		int err = errno;
		fflush(stdout);
		perror("dirwd");
		status = err;
		return;
	}
	if (token_count == 2 && strcmp(tokens[1], "full") == 0) {
		printf("%s\n", cwd);
	} 
	else {
		char* base = strrchr(cwd, '/');
		if (base == NULL) {
			printf("%s\n", cwd);
		} 
		else {
			if (strlen(base) == 1) printf("%s\n", base);
			else printf("%s\n", base + 1);
		}
	}
}

void execute_dirmk(int token_count) {
	if (token_count > 2) {
		int err = errno;
		fflush(stdout);
		perror("dirmk");
		status = err;
		return;
	}
	if (mkdir(tokens[1], 0777) == -1) {
		int err = errno;
		fflush(stdout);
		perror("dirmk");
		status = err;
	}
}

void execute_dirrm(int token_count) {
	if (token_count != 2) {
		int err = errno;
		fflush(stdout);
		perror("dirrm");
		status = err;
		return;
	}
	if (rmdir(tokens[1]) == -1) {
		int err = errno;
		fflush(stdout);
		perror("dirrm");
		status = err;
	}
}

void execute_dirls(int token_count) {
	DIR *dir;
	struct dirent *entry;
	if (token_count > 2) {
		int err = errno;
		fflush(stdout);
		perror("dirls");
		status = err;
		return;
	}
	
	char *path;
	if (token_count == 2) {
		path = tokens[1];
	} 
	else {
		path = ".";
	}
	
	dir = opendir(path);
	if (dir == NULL) {
		int err = errno;
		fflush(stdout);
		perror("dirls");
		status = err;
		return;
	}
	
	while ((entry = readdir(dir)) != NULL) {
		printf("%s  ", entry->d_name);
	}
	printf("\n");
	closedir(dir);
}

void execute_basename(int token_count) {
	if (token_count == 1) {
		status = 1;
	}
	else {
		int pos = 0;
		for (int i = 0; i < strlen(tokens[1]); i++) {
			if (tokens[1][i] == '/') pos = i;
		}
		for (int i = pos+1; i < strlen(tokens[1]); i++) {
			printf("%c", tokens[1][i]);	
		}
		printf("\n");
		status = 0;
	}
}

void execute_dirname(int token_count) {
	if (token_count == 1) {
		status = 1;
	}
	else {
		int pos = 0;
		for (int i = 0; i < strlen(tokens[1]); i++) {
			if (tokens[1][i] == '/') pos = i;
		}
		for (int i = 0; i < pos; i++) {
			printf("%c", tokens[1][i]);	
		}
		printf("\n");
		status = 0;
	}
}


void execute_calc(int token_count) {
	int a = atoi(tokens[1]);
	int b = atoi(tokens[3]);
	int res = 0;	
	char* op = tokens[2];
	
	if (strcmp(op, "+") == 0) res = a+b;
	else if (strcmp(op, "-") == 0) res = a-b;	
	else if (strcmp(op, "*") == 0) res = a*b;
	else if (strcmp(op, "/") == 0) res = a/b;
	else if (strcmp(op, "%") == 0) res = a%b;
	
	printf("%d\n", res);
	status = 0;
}

void execute_sum(int token_count) {
	if (token_count == 1) {
		printf("0\n");
		status = 0;
	}
	else {
		int sum = 0;
		for (int i = 1; i < token_count; i++) {
			int num = atoi(tokens[i]);
			sum += num;
		}
		printf("%d\n", sum);
		status = 0;
	}
}

void execute_len(int token_count) {
	if (token_count == 1) {
		printf("0\n");
		status = 0;
	}
	else {
		int len = 0;
		for (int i = 1; i < token_count; i++) {
			len += strlen(tokens[i]);
		}
		printf("%d\n", len);
		status = 0;
	}
}

void execute_print(int token_count) {
	if (token_count >= 2) {
		for (int i = 1; i < token_count; i++) {
			if (i == 1) printf("%s", tokens[i]);
			else printf(" %s", tokens[i]);
		}
		status = 0;
	}
	status = 0;
}

void execute_echo(int token_count) {
	if (token_count >= 2) {
		for (int i = 1; i < token_count; i++) {
			if (i == 1) printf("%s", tokens[i]);
			else printf(" %s", tokens[i]);
		}
	}
	printf("\n");
	status = 0;
}

void execute_pid () { 
	printf("%d\n", getpid());
	status = 0;
}

void execute_ppid () { 
	printf("%d\n", getppid());
	status = 0;
}

void execute_uid () { 
	printf("%d\n", getuid());
	status = 0;
}

void execute_euid () { 
	printf("%d\n", geteuid());
	status = 0;
}

void execute_gid () { 
	printf("%d\n", getgid());
	status = 0;
}

void execute_egid () { 
	printf("%d\n", getegid());
	status = 0;
}

void execute_sysinfo() {
	struct utsname uts;
	if (uname(&uts) == -1) {
		int err = errno;
		perror("uname");
		status = err;
		return;
	}
	printf("Sysname: %s\n", uts.sysname);
	printf("Nodename: %s\n", uts.nodename);
	printf("Release: %s\n", uts.release);
	printf("Version: %s\n", uts.version);
	printf("Machine: %s\n", uts.machine);
	status = 0;
}

void execute_proc (int token_count) {
	if (token_count == 1) {
		printf("%s\n", proc_path);
		status = 0;
	}
	else {
		char* dir = tokens[1];
		if (access(dir, F_OK|R_OK) != -1){
			strcpy(proc_path,dir);
			status = 0;
		}
		else {
			status = 1;
		}
	}
}	

void execute_pids () {
	DIR* dir;
	struct dirent* ent;
	
	dir = opendir(proc_path);
	int pids[MAX_PATH];
	int len = 0;
	while ((ent = readdir(dir)) != NULL) {
		if(ent->d_type == DT_DIR) {
			char* end;
			int pid = atoi(ent->d_name);
			if(pid > 0) {
				pids[len] = pid;
				len++;
			}
		}
	}
	
	qsort(pids, len, sizeof(int), cmp);
	for (int i = 0; i < len; i++) {
		printf("%d\n", pids[i]);
	}
	status = 0;
}

void execute_pinfo() {
	DIR* dir;
	struct dirent* ent;
	
	dir = opendir(proc_path);
	struct Process procs[MAX_PROC];
	
	int len = 0;
	while ((ent = readdir(dir)) != NULL) {
		if(ent->d_type == DT_DIR) {
			int pid = atoi(ent->d_name);
			if(pid > 0) {
				procs[len].pid = pid;
				
				char stat[MAX_PATH];
				sprintf(stat, "%s/%d/stat", proc_path, pid);
				int stat_file = open(stat, O_RDONLY);
				
				char buffer[MAX_CHARS];
				int bytes = 0;
				while ((bytes = read(stat_file, buffer, MAX_CHARS)) != 0) {}
			
				char curr[MAX_NAME];
				strcpy(curr, strtok(buffer, " "));		
				for(int i = 0; i < 4; i++) {
					strcpy(curr, strtok(NULL, " "));
					if (i == 0) {
						char name[MAX_CHARS];
						int k = 1;
						while (curr[k] != ')'){
							name[k-1] = curr[k];
							k++;
						}
						name[k-1] = '\0';
						strcpy(procs[len].name, name);
					}
					if (i == 1) {
						if (strlen(curr) == 1){
							char st = curr[0];
							procs[len].state = st;
						}
					}
					if (i == 2) {
						int ppid = atoi(curr);
						procs[len].ppid = ppid;
					}
				}
				close(stat_file);
				len++;
			}
		}
	}
	
	qsort(procs, len, sizeof(struct Process), proc_cmp);
	printf("%5s %5s %6s %s\n", "PID", "PPID", "STANJE", "IME");
	for (int i = 0; i < len; i++) {
		printf("%5d %5d %6c %s\n", procs[i].pid, procs[i].ppid, procs[i].state, procs[i].name);
	}
	status = 0;
}

void execute_waitone (int token_count) {
	if (token_count == 1) {
		int new_status = 0;
		if (waitpid(-1, &new_status, 0) == -1) {
			status = 0;
		}
		else {
			status = WEXITSTATUS(new_status);
		}
	}
	else if(token_count == 2) {
		int pid = atoi(tokens[1]);
		int new_status = 0;
		if (waitpid(pid, &new_status, 0) == -1) {
			status = 0;
		}
		else {
			status = WEXITSTATUS(new_status);
		}
		
	}
}

void execute_waitall() {
	while(wait(NULL) > 0) {}
	status = 0;
}

void EXECUTE (int token_count) {
	if (strcmp(tokens[0], "debug") == 0) {
		execute_debug(token_count);
	}
	else if (strcmp(tokens[0], "prompt") == 0) {
		execute_prompt(token_count);
	}
	else if (strcmp(tokens[0], "status") == 0) {
		execute_status();
	} 
	else if (strcmp(tokens[0], "exit") == 0) {
		execute_exit(token_count);
	}
	else if (strcmp(tokens[0], "help") == 0) {
		execute_help();
	}
	else if (strcmp(tokens[0], "print") == 0) {
		execute_print(token_count);
	} 
	else if (strcmp(tokens[0], "echo") == 0) {
		execute_echo(token_count);
	}
	else if (strcmp(tokens[0], "len") == 0) {
		execute_len(token_count);
	}
	else if (strcmp(tokens[0], "sum") == 0) {
		execute_sum(token_count);
	}
	else if (strcmp(tokens[0], "calc") == 0) {
		execute_calc(token_count);
	}
	else if (strcmp(tokens[0], "basename") == 0) {
		execute_basename(token_count);
	}
	else if (strcmp(tokens[0], "dirname") == 0) {
		execute_dirname(token_count);
	}
	else if (strcmp(tokens[0], "dirch") == 0) {
		execute_dirch(token_count);
	}
	else if (strcmp(tokens[0], "dirwd") == 0) {
		execute_dirwd(token_count);
	}
	else if (strcmp(tokens[0], "dirmk") == 0) {
		execute_dirmk(token_count);
	}
	else if (strcmp(tokens[0], "dirrm") == 0) {
		execute_dirrm(token_count);
	}
	else if (strcmp(tokens[0], "dirls") == 0) {
		execute_dirls(token_count);
	}
	else if (strcmp(tokens[0], "rename") == 0) {
		execute_rename(token_count);
	}
	else if (strcmp(tokens[0], "unlink") == 0) {
		execute_unlink(token_count);
	}
	else if (strcmp(tokens[0], "remove") == 0) {
		execute_remove(token_count);
	}
	else if (strcmp(tokens[0], "linkhard") == 0) {
		execute_linkhard(token_count);
	}
	else if (strcmp(tokens[0], "linksoft") == 0) {
		execute_linksoft(token_count);
	}
	else if (strcmp(tokens[0], "linkread") == 0) {
		execute_linkread(token_count);
	}
	else if (strcmp(tokens[0], "linklist") == 0) {
		execute_linklist(token_count);
	}
	else if (strcmp(tokens[0], "cpcat") == 0) {
		execute_cpcat(token_count);
	}
	else if (strcmp(tokens[0], "pid") == 0) {
		execute_pid();
	}
	else if (strcmp(tokens[0], "ppid") == 0) {
		execute_ppid();
	}
	else if (strcmp(tokens[0], "uid") == 0) {
		execute_uid();
	}
	else if (strcmp(tokens[0], "euid") == 0) {
		execute_euid();
	}
	else if (strcmp(tokens[0], "gid") == 0) {
		execute_gid();
	}
	else if (strcmp(tokens[0], "egid") == 0) {
		execute_egid();
	}
	else if (strcmp(tokens[0], "sysinfo") == 0) {
		execute_sysinfo();
	}
	else if (strcmp(tokens[0], "proc") == 0) {
		execute_proc(token_count);
	}
	else if (strcmp(tokens[0], "pids") == 0) {
		execute_pids();
	}
	else if (strcmp(tokens[0], "pinfo") == 0) {
		execute_pinfo();
	}
	else if (strcmp(tokens[0], "waitone") == 0) {
		execute_waitone(token_count);
	}
	else if (strcmp(tokens[0], "waitall") == 0) {
		execute_waitall();
	}
}

void execute_builtin (int token_count) { 
	if (background) {
		fflush(stdout);
		fflush(stdin);
		int pid = fork();

		if (pid > 0) {
			//waitpid(pid, &status, 0);
			//status = WEXITSTATUS(status);
		} 
		else {
			if (rd_in) {
				int in = open(input, O_RDONLY, 0777);
				dup2(in, STDIN_FILENO);
				close(in);
			}
			if (rd_out) {
				int out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0777);
				dup2(out, STDOUT_FILENO);
				close(out);
			}
			EXECUTE(token_count);
			exit(status);
		}
	}
	else {
		int origin = dup(STDIN_FILENO);
		int origout = dup(STDOUT_FILENO);                   
		fflush(stdout);
		
		if (rd_in) {
			int in = open(input, O_RDONLY, 0777);
			dup2(in, STDIN_FILENO);
			close(in);
		}
		if (rd_out) {
			int out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0777);
			dup2(out, STDOUT_FILENO);
			close(out);
		}
		
		EXECUTE(token_count);
		
		fflush(stdout);
		if (rd_in) {
			dup2(origin, STDIN_FILENO);
			close(origin);
		}
		if (rd_out) {
			dup2(origout, STDOUT_FILENO);
			close(origout);
		}
		//EXECUTE(token_count);
	}
}

void execute_external (int token_count) {
	fflush(stdin);
	fflush(stdout);
	int pid = fork();
	
	char* command[token_count + 1];
	for (int i = 0; i < token_count; i++) {
		command[i] = tokens[i];	
	}
	command[token_count] = NULL;
	
	if (pid > 0) {
		if(!background){
			int new_status = 0;
           		while(waitpid(pid, &new_status, WNOHANG) == 0){}
			status = WEXITSTATUS(new_status);
		}
	} 	
	else {
		execvp(tokens[0], command);
		int err = errno;
		perror("exec");
		status = err;
		exit(status);
	}
}

void find_builtin (int token_count) {
	if (background) token_count--;
	if (strcmp(tokens[0], "debug") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "prompt") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "status") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "exit") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "help") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "print") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "echo") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "len") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "sum") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "calc") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "basename") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "dirname") == 0) {
		execute_builtin(token_count);
	} 
	else if (strcmp(tokens[0], "dirch") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "dirwd") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "dirmk") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "dirrm") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "dirls") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "rename") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "unlink") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "remove") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "linkhard") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "linksoft") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "linkread") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "linklist") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "cpcat") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "pid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "ppid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "uid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "euid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "gid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "egid") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "sysinfo") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "proc") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "pids") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "pinfo") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "waitone") == 0) {
		execute_builtin(token_count);
	}
	else if (strcmp(tokens[0], "waitall") == 0) {
    		execute_builtin(token_count);
    	}
    	else if (strcmp(tokens[0], "pipes") == 0) {
    		execute_pipes(token_count);
    	}	
	else {
		int origin = dup(STDIN_FILENO);
		int origout = dup(STDOUT_FILENO);                   
		fflush(stdout);
		if (rd_in) {
			int in = open(input, O_RDONLY, 0777);
			dup2(in, STDIN_FILENO);
			close(in);
		}
		if (rd_out) {
			int out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0777);
			dup2(out, STDOUT_FILENO);
			close(out);
		}
		
		execute_external(token_count);
		
		fflush(stdout);
		if (rd_in) {
			dup2(origin, STDIN_FILENO);
			close(origin);
		}
		if (rd_out) {
			dup2(origout, STDOUT_FILENO);
			close(origout);
		}
    	}
}

void if_rd(int token_count) {
	for (int i = 0; i < token_count; i++) {
		if (tokens[i][0] == '>') {
			strcpy(output, &tokens[i][1]);
			strcpy(tokens[i], output);
			rd_out = 1;
		}
		if (tokens[i][0] == '<') {
			strcpy(input, &tokens[i][1]);
			strcpy(tokens[i], input);
			rd_in = 1;
		}
	}
}


void execute_pipes(int token_count) {
	int fd1[2];
	pipe(fd1);
	fflush(stdin);
	
	if_rd(token_count);
	
	if(rd_out && rd_in) {
		token_count -= 2;
		tokens[token_count] = NULL;
		tokens[token_count+1] = NULL;
	} 
	else if (rd_out){
		token_count--;
		tokens[token_count] = NULL;
	}
	else if (rd_in){
		token_count--;
		tokens[token_count] = NULL;
	}
	
	int in = -1;
	int out = -1;
	if (rd_in) in = open(input, O_RDONLY, 0777);
	if (rd_out) out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0777);
	
	rd_in = 0;
	rd_out = 0;
	
	char* args[token_count + 1];
	for (int i = 0; i < token_count; i++) {
		args[i] = tokens[i];	
	}
	args[token_count] = NULL;
	int pipe_comm = token_count;
	
	if (!fork()) {
		 if (in != -1) {
		    dup2(in, 0);
		    close(in);
		}
	
		char curr[MAX_CHARS];
		strcpy(curr, args[1]);

		int i = 0;
		while (tokens[i] != NULL){
			tokens[i] = NULL;
			i++;
		}

		token_count = tokenize(curr);
		tokens[token_count] = NULL;
		
		fflush(stdout);
		dup2(fd1[1], 1);
		close(fd1[0]);
		close(fd1[1]);

		background = 0;
		find_builtin(token_count);
		exit(42);
	}
	
	int fd2[2];
	for (int i = 1; i < pipe_comm - 2; i++) {
		fd2[0] = fd1[0];
		fd2[1] = fd1[1];
		pipe(fd1);

		fflush(stdin);
		if (!fork()) {
			background = 0;
			
			dup2(fd2[0], 0);
			dup2(fd1[1], 1);
			
			close(fd1[0]);
			close(fd1[1]);
			close(fd2[0]);
			close(fd2[1]);
			
			char curr[MAX_CHARS];
			strcpy(curr, args[i+1]);
			
			int j = 0;
			while (tokens[j] != NULL){
				tokens[j] = NULL;
				j++;
			}
			
			token_count = tokenize(curr);
			tokens[token_count] = NULL;
			
			find_builtin(token_count);
			exit(42);
		}
		close(fd2[0]);
		close(fd2[1]);
	}

	fd2[0] = fd1[0];
	fd2[1] = fd1[1];
	
	fflush(stdin);
	if (!fork()) {
		char curr[MAX_CHARS];
		strcpy(curr, args[pipe_comm-1]);
		
		int i = 0;
		while (tokens[i] != NULL){
			tokens[i] = NULL;
			i++;
		}
		
		token_count = tokenize(curr);
		tokens[token_count] =  NULL;
	
		background = 0;
		dup2(fd2[0], 0);
		
		if (out != -1) {
			dup2(out, 1);
			close(out);
		}
		
		close(fd2[0]);
		close(fd2[1]);
		
		if (in != -1) close(in);
		if (out != -1) close(out);
		
		find_builtin(token_count);
		exit(42);
	}
	
	close(fd2[0]);
	close(fd2[1]);
	execute_waitall();
}

int main() {
	int interactive = isatty(STDIN_FILENO);
	strcpy(prompt, "mysh");
	strcpy(proc_path, "/proc");

	while (1) {
		signal(SIGCHLD, handle_sigchld);
		fflush(stdout);
		fflush(stdin);
		fflush(stderr);
		
		if (interactive) {
			write(STDOUT_FILENO, prompt, strlen(prompt));
			write(STDOUT_FILENO, "> ", 2);
		}

		rd_out = 0;
		rd_in = 0;

		fgets(line, sizeof(line), stdin);
		if (feof(stdin)) {
			break;
		}

		strcpy(line1, line);
		int token_count = tokenize(line);
		if (token_count == 0) continue;
		else {
			if (strcmp(tokens[token_count-1], "&") == 0) background = 1;
			else background = 0;
			
			find_builtin(token_count);
		}
		rd_out = 0;
		rd_in = 0;
	}

	//exit(status);
}	
