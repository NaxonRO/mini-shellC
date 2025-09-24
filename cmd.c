// SPDX-License-Identifier: BSD-3-Clause

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <string.h>

#include "cmd.h"
#include "utils.h"

#define READ		0
#define WRITE		1

/**
 * Internal change-directory command.
 */
static bool shell_cd(word_t *dir)
{
	/* TODO: Execute cd. */
	char *target_dir = NULL;

	// Daca directorul este nespecificat, schimbam catre director HOME
	if (dir == NULL) {
		target_dir = getenv("HOME");
		if (!target_dir) {
			fprintf(stderr, "cd: HOME not set\n");
			return 1;
		}
	} else {
		target_dir = get_word(dir);
	}

	// Incercam sa schimbam directorul curent
	if (chdir(target_dir) != 0) {
		if (dir != NULL)
			free(target_dir);
		return 1;
	}

	// Daca s-a alocat memorie pentru target_dir, elibaram sursa
	if (dir != NULL)
		free(target_dir);

	return 0;
}

/**
 * Internal exit/quit command.
 */
static int shell_exit(void)
{
	/* TODO: Execute exit/quit. */

	return SHELL_EXIT; /* TODO: Replace with actual exit code. */
}
/**
 * Parse a simple command (internal, environment variable assignment,
 * external command).
 */
static int parse_simple(simple_command_t *s, int level, command_t *father)
{
	/* TODO: Sanity checks. */
	// Verificam daca structura comenzii si verbul sunt valabile
	if (!s || !s->verb)
		return -1;
	// Obtinem comanda principala
	char *command = get_word(s->verb);

	/* TODO: If builtin command, execute the command. */
	// Verificam daca este o comanda build-in
	if (strcmp(command, "cd") == 0) {
		// Luam fisierele de eroare si iesire
		char *err_file = s->err ? get_word(s->err) : NULL;
		char *out_file = s->out ? get_word(s->out) : NULL;

		// Salvam descriptorii standard pentru STEDD si STDOUT
		int saved_stderr = -1, saved_stdout = -1;

		// Redirectam erorile, daca este specificat un fisier de eroare
		if (err_file) {
			int fd_err = open(err_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);

			if (fd_err >= 0) {
				saved_stderr = dup(STDERR_FILENO);
				dup2(fd_err, STDERR_FILENO);
				close(fd_err);
			} else {
				perror("Error opening error file");
				free(err_file);
				free(command);
				return 1;
			}
			free(err_file);
		}

		// Redirectionam iesirea standard, daca este specificat un fisier de iesire
		if (out_file) {
			int fd_out = open(out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);

			if (fd_out >= 0) {
				saved_stdout = dup(STDOUT_FILENO);
				dup2(fd_out, STDOUT_FILENO);
				close(fd_out);
			} else {
				perror("Error opening output file");
				free(out_file);
				free(command);
				return 1;
			}
			free(out_file);
		}

		// Daca ajungem pana aici, executam comanda cd
		int ret = shell_cd(s->params);

		// Restauram descriptorii initiali pentru STDERR si STDOUT
		if (saved_stderr >= 0) {
			dup2(saved_stderr, STDERR_FILENO);
			close(saved_stderr);
		}

		if (saved_stdout >= 0) {
			dup2(saved_stdout, STDOUT_FILENO);
			close(saved_stdout);
		}
		free(command);
		return ret;
	}
	// Verificam daca comanda este exit sau quit
	if (strcmp(command, "exit") == 0 || strcmp(command, "quit") == 0) {
		free(command);
		return shell_exit();
	}

	/* TODO: If variable assignment, execute the assignment and return
	 * the exit status.
	 */
	// Gestionam atribuirea de variabile
	char *equal = strchr(command, '=');

	if (equal) {
		*equal = '\0';
		// Luam numele variabilei si valoarea
		char *var = command;
		char *value = equal + 1;

		// Setam variabila de mediu
		if (setenv(var, value, 1) != 0) {
			free(command);
			return 1;
		}
		free(command);
		return 0;
	}

	/* TODO: If external command:
	 *   1. Fork new process
	 *     2c. Perform redirections in child
	 *     3c. Load executable in child
	 *   2. Wait for child
	 *   3. Return exit status
	 */
	// Comanda externa, cream un proces nou pentru a o executa
	pid_t pid = fork();

	switch (pid) {
	// Eroare la fork
	case -1:
		free(command);
		DIE(pid < 0, "fork");
	// Procesul copil
	case 0: {
		// Daca iesirea standard si erorile sunt redirectionate in acelasi fisier
		if (s->out && s->err && strcmp(get_word(s->out), get_word(s->err)) == 0) {
			char *output = get_word(s->out);
			int fd_out = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0644);

			DIE(fd_out < 0, "open");
			dup2(fd_out, STDOUT_FILENO);
			dup2(fd_out, STDERR_FILENO);
			close(fd_out);
			free(output);
		} else {
			// Redirectionam intrarea, daca este specificata
			if (s->in) {
				char *input = get_word(s->in);
				int fd = open(input, O_RDONLY);

				DIE(fd < 0, "open output file");
				dup2(fd, STDIN_FILENO);
				close(fd);
			}
			// Redirectionam iesirea, daca este specificata
			if (s->out) {
				char *output = get_word(s->out);
				int flags = O_WRONLY | O_CREAT | ((s->io_flags & IO_OUT_APPEND) ? O_APPEND : O_TRUNC);
				int fd_out = open(output, flags, 0644);

				DIE(fd_out < 0, "open output file");
				dup2(fd_out, STDOUT_FILENO);
				close(fd_out);
				free(output);
			}
			// Redirectionam erorile, daca este specificat fisierul
			if (s->err) {
				char *err = get_word(s->err);
				int flags = O_WRONLY | O_CREAT | ((s->io_flags & IO_ERR_APPEND) ? O_APPEND : O_TRUNC);
				int fd_err = open(err, flags, 0644);

				DIE(fd_err < 0, "open error file");
				dup2(fd_err, STDERR_FILENO);
				close(fd_err);
				free(err);
			}
		}

		// Pregatim argumentele si executam comanda externa
		int argc;
		char **argv = get_argv(s, &argc);

		// Apelam execvp pentru a incarca executabilul
		execvp(argv[0], argv);
		fprintf(stderr, "Execution failed for '%s'\n", argv[0]);
		exit(EXIT_FAILURE);
	}

	default: {
		// Procesul parinte
		int status;

		// Asteptam terminarea procesului copil
		waitpid(pid, &status, 0);
		free(command);
		return WIFEXITED(status) ? WEXITSTATUS(status) : -1; /* TODO: Replace with actual exit status. */
	}
	}
}

/**
 * Process two commands in parallel, by creating two children.
 */
static bool run_in_parallel(command_t *cmd1, command_t *cmd2, int level,
		command_t *father)
{
	/* TODO: Execute cmd1 and cmd2 simultaneously. */
	// Executam cmd1 si cmd2 simultan folosind procese copil
	pid_t pid1, pid2;
	int ret;

	// Creeam primul proces copil pentru cmd1
	pid1 = fork();
	switch (pid1) {
	case -1:
		DIE(pid1 < 0, "fork for cmd1");
	case 0:
		// Executam procesul
		ret = parse_command(cmd1, level + 1, father);

		exit(ret);
		break;
	default:
		break;
	}

	// La fel ca pentru cmd1, doar ca pentru cmd2
	pid2 = fork();
	switch (pid2) {
	case -1:
		DIE(pid2 < 0, "fork for cmd2");
	case 0:
		ret = parse_command(cmd2, level + 1, father);

		exit(ret);
		break;
	default:
		break;
	}

	// Asteptam finalizarea proceselor copil si verificam statusurile
	int status1, status2;

	waitpid(pid1, &status1, 0);
	waitpid(pid2, &status2, 0);
	return WIFEXITED(status1) && WEXITSTATUS(status1) == 0 &&
		WIFEXITED(status2) && WEXITSTATUS(status2) == 0; /* TODO: Replace with actual exit status. */
}

/**
 * Run commands by creating an anonymous pipe (cmd1 | cmd2).
 */
static bool run_on_pipe(command_t *cmd1, command_t *cmd2, int level,
		command_t *father)
{
	/* TODO: Redirect the output of cmd1 to the input of cmd2. */
	// Redirectionam iesirea cmd1 catre intrarea cmd2 folosind pipe
	int pipefd[2];
	pid_t pid;
	pid_t child_pid;

	// Creeam un pipe anonim
	if (pipe(pipefd) == -1)
		DIE(1, "pipe creation");

	// Creeam procesul principal care va gestiona cele doua comenzi
	pid = fork();
	switch (pid) {
	case -1:
	// Eroare la fork
		return false;

	case 0:
	// Codul pentru procesul principal
		child_pid = fork();

		switch (child_pid) {
		case -1:
		// Eroare la fork
			exit(EXIT_FAILURE);

		case 0:
		// Codul pentru procesul copil care ruleaza cmd1
			// Incheiem capatul de citire al pipe-ului
			close(pipefd[READ]);
			if (dup2(pipefd[WRITE], STDOUT_FILENO) == -1)
				DIE(1, "dup2 cmd1");
			// Incheiem capatul de scriere
			close(pipefd[WRITE]);
			// Rulam cmd1
			exit(parse_command(cmd1, level + 1, father));

		default:
		// Codul pentru procesul copil care ruleaza cmd2
			// Inchidem capatul de scriere
			close(pipefd[WRITE]);
			if (dup2(pipefd[READ], STDIN_FILENO) == -1)
				DIE(1, "dup2 cmd2");
			// Incheiem capatul de citire
			close(pipefd[READ]);
			// Rulam cmd2
			exit(parse_command(cmd2, level + 1, father));
		}

	default:// codul pentru procesul parinte
		// Inchidem capatul de citire si de scriere
		close(pipefd[READ]);
		close(pipefd[WRITE]);

		// Asteptam finalizarea proceselor copil si verificam statusurile
		int status1, status2;

		waitpid(pid, &status1, 0);
		waitpid(-1, &status2, 0);

		return WIFEXITED(status1) && WEXITSTATUS(status1) == 0 &&
			   WIFEXITED(status2) && WEXITSTATUS(status2) == 0;
	}
	return true;/* TODO: Replace with actual exit status. */
}

/**
 * Parse and execute a command.
 */
int parse_command(command_t *c, int level, command_t *father)
{
	/* TODO: sanity checks */
	// Verificam daca comanda este valida
	if (!c)
		return -1;

	if (c->op == OP_NONE) {
		/* TODO: Execute a simple command. */
		// Executam o comanda simpla
		if (c->scmd)
			return parse_simple(c->scmd, level, father);

		return -1; /* TODO: Replace with actual exit code of command. */
	}

	// Variabila prin care retinem statusul executiei
	int status = 0;

	switch (c->op) {
	case OP_SEQUENTIAL:
		/* TODO: Execute the commands one after the other. */
		// Executam comanda cmd1, apoi cmd2 secvential
		parse_command(c->cmd1, level + 1, c);
		status = parse_command(c->cmd2, level + 1, c);
		break;

	case OP_PARALLEL:
		/* TODO: Execute the commands simultaneously. */
		// Executam cmd1 si cmd2 simultan
		status = run_in_parallel(c->cmd1, c->cmd2, level + 1, c);
		break;

	case OP_CONDITIONAL_NZERO:
		/* TODO: Execute the second command only if the first one
		 * returns non zero.
		 */
		// Executam cmd2 doar daca cmd1 returneaza un code de iesire diferit de 0
		status = parse_command(c->cmd1, level + 1, c);
		if (status != 0)
			status = parse_command(c->cmd2, level + 1, c);
		break;

	case OP_CONDITIONAL_ZERO:
		/* TODO: Execute the second command only if the first one
		 * returns zero.
		 */
		// Executam cmd2 doar daca cmd1 returneaza 0
		status = parse_command(c->cmd1, level + 1, c);
		if (status == 0)
			status = parse_command(c->cmd2, level + 1, c);
		break;

	case OP_PIPE:
		/* TODO: Redirect the output of the first command to the
		 * input of the second.
		 */
		// Redirectinam iesirea cmd1 catre intrarea cmd2 folosind un pipe
		status = run_on_pipe(c->cmd1, c->cmd2, level + 1, c);
		break;

	default:
		return SHELL_EXIT;
	}

	// Returnam statusul executiei comenzii
	return status; /* TODO: Replace with actual exit code of command. */
}
