// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Conquer - Classic Multi-Player Strategy Game
 *
 * Copyright (C) 2025 Juan Manuel Méndez Rey <vejeta@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*
 * secureX.c: privilege handling, bounded strings and process control
 *
 * Both conquer and conqrun are normally installed set-user-id (and/or
 * set-group-id) so that players can update the shared game files.  That
 * makes everything a player controls -- arguments, environment, files
 * in their home directory, terminal input -- hostile input to a
 * privileged program.  The routines here give the rest of the code a
 * small number of safe primitives:
 *
 *   priv_*()        switch between the player's identity (for the
 *                   player's own files) and the game identity (for the
 *                   game files), and drop privileges permanently before
 *                   running another program.
 *   cq_strl*()      bounded string copies (see the STRCPY family of
 *                   macros in sysconf.h).
 *   cq_name_ok()    validation of names used as file name components.
 *   cq_run(),
 *   cq_popen_*()    run helper programs without a shell.
 *   cq_remove_files() remove files by prefix/suffix without a shell.
 *   cq_crypt()      password hashing that never returns NULL.
 */
#include "dataX.h"
#include <dirent.h>
#include <pwd.h>

/* the default search path used while running with privileges */
#ifndef SAFE_PATH
#define SAFE_PATH "/usr/bin:/bin:/usr/local/bin"
#endif /* SAFE_PATH */

/* identities recorded at startup */
static uid_t real_uid, game_uid;
static gid_t real_gid, game_gid;
static int priv_ready = FALSE;
static int is_setid = FALSE;
static char *user_path = NULL;

/* PRIV_FATAL -- report a privilege failure and stop immediately */
static void
priv_fatal(const char *what)
{
  /* never continue with an unknown identity */
  fprintf(stderr, "\nconquer: %s failed: %s\n", what, strerror(errno));
  _exit(FAIL);
}

/* PRIV_INIT -- record identities and sanitize the environment
 *
 * Must be called first thing in main(), before any other processing.
 */
void
priv_init(void)
{
  const char *p;
  static const char *const unsafe_env[] = {
    "IFS", "ENV", "BASH_ENV", "CDPATH", "GZIP", "GZIP_OPT",
    "LD_PRELOAD", "LD_LIBRARY_PATH", "DYLD_INSERT_LIBRARIES",
    "DYLD_LIBRARY_PATH", "TMPDIR", NULL
  };
  int i;

  real_uid = getuid();
  game_uid = geteuid();
  real_gid = getgid();
  game_gid = getegid();
  is_setid = (real_uid != game_uid) || (real_gid != game_gid);
  priv_ready = TRUE;

  if (is_setid) {
    /* keep the player's PATH for the (unprivileged) editor only */
    if ((p = getenv("PATH")) != NULL) {
      user_path = strdup(p);
    }
    if (setenv("PATH", SAFE_PATH, 1) != 0) {
      priv_fatal("setenv(PATH)");
    }
    for (i = 0; unsafe_env[i] != NULL; i++) {
      (void) unsetenv(unsafe_env[i]);
    }
  }
}

/* PRIV_IS_SETID -- TRUE if running with privileges from set[ug]id */
int
priv_is_setid(void)
{
  return(is_setid);
}

/* PRIV_TRUSTED -- TRUE if the invoking user may redirect the program
 *
 * The game administrator (LOGIN) and anyone running an unprivileged
 * copy may point conquer at arbitrary directories and helper programs;
 * other players are restricted to the installed campaign directories.
 */
int
priv_trusted(void)
{
  struct passwd *pw;

  if (!is_setid) return(TRUE);
  if ((pw = getpwuid(real_uid)) == NULL) return(FALSE);
  return(strcmp(pw->pw_name, LOGIN) == 0);
}

/* PRIV_USER -- temporarily act as the invoking user */
void
priv_user(void)
{
  if (!is_setid) return;
  if ((real_gid != game_gid) && (setegid(real_gid) != 0)) {
    priv_fatal("setegid(user)");
  }
  if ((real_uid != game_uid) && (seteuid(real_uid) != 0)) {
    priv_fatal("seteuid(user)");
  }
}

/* PRIV_GAME -- return to the game identity after priv_user() */
void
priv_game(void)
{
  if (!is_setid) return;
  if ((real_uid != game_uid) && (seteuid(game_uid) != 0)) {
    priv_fatal("seteuid(game)");
  }
  if ((real_gid != game_gid) && (setegid(game_gid) != 0)) {
    priv_fatal("setegid(game)");
  }
}

/* PRIV_DROP -- permanently become the invoking user
 *
 * Used in a child process before running a program on behalf of the
 * player.  The real, effective and saved ids are all reset, and the
 * result is verified: if the game identity can be regained, we stop.
 */
void
priv_drop(void)
{
  if (!is_setid) return;

#if defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__) || \
    defined(__DragonFly__)
  if (setresgid(real_gid, real_gid, real_gid) != 0) {
    priv_fatal("setresgid");
  }
  if (setresuid(real_uid, real_uid, real_uid) != 0) {
    priv_fatal("setresuid");
  }
#else
  /* macOS, NetBSD: setre[ug]id also resets the saved ids */
  if (setregid(real_gid, real_gid) != 0) {
    priv_fatal("setregid");
  }
  if (setreuid(real_uid, real_uid) != 0) {
    priv_fatal("setreuid");
  }
#endif

  /* verify that there is no way back */
  if ((getuid() != real_uid) || (geteuid() != real_uid) ||
      (getgid() != real_gid) || (getegid() != real_gid)) {
    errno = EPERM;
    priv_fatal("privilege drop");
  }
  if ((game_uid != real_uid) && (seteuid(game_uid) == 0)) {
    errno = EPERM;
    priv_fatal("privilege drop (uid could be regained)");
  }
  if ((game_gid != real_gid) && (setegid(game_gid) == 0)) {
    errno = EPERM;
    priv_fatal("privilege drop (gid could be regained)");
  }

  /* hand the player's own search path back */
  if (user_path != NULL) {
    (void) setenv("PATH", user_path, 1);
  }
}

/* CQ_STRLCPY -- bounded string copy; always terminates if size > 0
 *               returns strlen(src) so truncation can be detected */
size_t
cq_strlcpy(char *dst, const char *src, size_t size)
{
  size_t len = strlen(src);

  if (size > 0) {
    size_t n = (len >= size) ? size - 1 : len;
    memmove(dst, src, n);
    dst[n] = '\0';
  }
  return(len);
}

/* CQ_STRLCAT -- bounded string concatenation; always terminates
 *               returns the length of the string it tried to create */
size_t
cq_strlcat(char *dst, const char *src, size_t size)
{
  size_t dlen = strnlen(dst, size);

  if (dlen == size) {
    return(size + strlen(src));
  }
  return(dlen + cq_strlcpy(dst + dlen, src, size - dlen));
}

/* CQ_NAME_OK -- TRUE if a name may safely be used in a file name
 *
 * Accepts 1..maxlen characters from [A-Za-z0-9_-], beginning with a
 * letter or digit.  This rules out path separators, "..", hidden files
 * and shell or option metacharacters.
 */
int
cq_name_ok(const char *name, int maxlen)
{
  int i;

  if ((name == NULL) || !isalnum((unsigned char) name[0])) {
    return(FALSE);
  }
  for (i = 0; name[i] != '\0'; i++) {
    if (i >= maxlen) return(FALSE);
    if (!isalnum((unsigned char) name[i]) &&
	(name[i] != '_') && (name[i] != '-')) {
      return(FALSE);
    }
  }
  return(TRUE);
}

/* CLOSE_EXTRA_FDS -- close everything but stdin, stdout and stderr */
static void
close_extra_fds(void)
{
  long fd, maxfd = sysconf(_SC_OPEN_MAX);

  if ((maxfd < 0) || (maxfd > 65536)) maxfd = 65536;
  for (fd = 3; fd < maxfd; fd++) {
    (void) close((int) fd);
  }
}

/* SPAWN -- start argv[0] (searched for in PATH) without a shell */
static pid_t
spawn(char *const argv[], int in_fd, int out_fd, int drop)
{
  pid_t pid;

  if ((pid = fork()) != 0) {
    return(pid);
  }

  /* the child */
  (void) signal(SIGPIPE, SIG_DFL);
  if ((in_fd >= 0) && (in_fd != 0)) {
    if (dup2(in_fd, 0) < 0) _exit(127);
  }
  if ((out_fd >= 0) && (out_fd != 1)) {
    if (dup2(out_fd, 1) < 0) _exit(127);
  }
  close_extra_fds();
  if (drop) priv_drop();
  execvp(argv[0], argv);
  _exit(127);
}

/* CQ_EXEC_USER -- in a child process: run a program as the player
 *
 * Closes every inherited descriptor except the standard ones, drops
 * all privileges for good and runs argv[0] (searched for in the
 * player's own PATH).  Never returns.
 */
void
cq_exec_user(char *const argv[])
{
  close_extra_fds();
  priv_drop();
  (void) signal(SIGPIPE, SIG_DFL);
  execvp(argv[0], argv);
  _exit(127);
}

/* CQ_WAITPID -- wait for a child; return its exit status, or -1 */
int
cq_waitpid(pid_t pid)
{
  int status;

  while (waitpid(pid, &status, 0) == -1) {
    if (errno != EINTR) return(-1);
  }
  if (WIFEXITED(status)) {
    return(WEXITSTATUS(status));
  }
  return(-1);
}

/* WAIT_FOR -- wait for a child; return its exit status, or -1 */
static int
wait_for(pid_t pid)
{
  return(cq_waitpid(pid));
}

/* CQ_RUN -- run a program with the given arguments and wait for it
 *           returns the exit status, or -1 if it could not be run */
int
cq_run(char *const argv[])
{
  pid_t pid;

  fflush(NULL);
  if ((pid = spawn(argv, -1, -1, FALSE)) < 0) {
    return(-1);
  }
  return(wait_for(pid));
}

/* the one helper process that may be attached to a stream */
static FILE *pipe_fp = NULL;
static pid_t pipe_pid = -1;
static void (*pipe_oldpipe)(int) = SIG_DFL;

/* CQ_POPEN_WRITE -- start a filter writing to outfile; return its input
 *
 * Example: cq_popen_write({"gzip", "-c", NULL}, "Data.tmp") stores the
 * compressed form of everything written to the stream in "Data.tmp".
 */
FILE *
cq_popen_write(char *const argv[], const char *outfile)
{
  int fds[2], out_fd;

  if (pipe_fp != NULL) return(NULL);
  out_fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0666);
  if (out_fd < 0) {
    return(NULL);
  }
  if (pipe(fds) != 0) {
    (void) close(out_fd);
    return(NULL);
  }
  fflush(NULL);
  pipe_pid = spawn(argv, fds[0], out_fd, FALSE);
  (void) close(fds[0]);
  (void) close(out_fd);
  if (pipe_pid < 0) {
    (void) close(fds[1]);
    return(NULL);
  }
  if ((pipe_fp = fdopen(fds[1], "w")) == NULL) {
    (void) close(fds[1]);
    (void) wait_for(pipe_pid);
    return(NULL);
  }

  /* a failing filter must produce a write error, not kill us */
  pipe_oldpipe = signal(SIGPIPE, SIG_IGN);
  return(pipe_fp);
}

/* CQ_POPEN_READ -- start a filter reading infile; return its output */
FILE *
cq_popen_read(char *const argv[], const char *infile)
{
  int fds[2], in_fd;

  if (pipe_fp != NULL) return(NULL);
  in_fd = open(infile, O_RDONLY | O_NOFOLLOW);
  if (in_fd < 0) {
    return(NULL);
  }
  if (pipe(fds) != 0) {
    (void) close(in_fd);
    return(NULL);
  }
  fflush(NULL);
  pipe_pid = spawn(argv, in_fd, fds[1], FALSE);
  (void) close(fds[1]);
  (void) close(in_fd);
  if (pipe_pid < 0) {
    (void) close(fds[0]);
    return(NULL);
  }
  if ((pipe_fp = fdopen(fds[0], "r")) == NULL) {
    (void) close(fds[0]);
    (void) wait_for(pipe_pid);
    return(NULL);
  }
  pipe_oldpipe = signal(SIGPIPE, SIG_IGN);
  return(pipe_fp);
}

/* CQ_PCLOSE -- close a cq_popen_*() stream
 *              returns 0 only if all I/O and the filter succeeded */
int
cq_pclose(FILE *fp)
{
  int ioerr, status;

  if ((fp == NULL) || (fp != pipe_fp)) return(-1);
  ioerr = ferror(fp);
  if (fclose(fp) != 0) ioerr = TRUE;
  status = wait_for(pipe_pid);
  (void) signal(SIGPIPE, pipe_oldpipe);
  pipe_fp = NULL;
  pipe_pid = -1;
  return((ioerr || (status != 0)) ? -1 : 0);
}

/* CQ_REMOVE_FILES -- remove files in the current directory whose names
 *                    begin with prefix and end with suffix */
int
cq_remove_files(const char *prefix, const char *suffix)
{
  DIR *dirp;
  struct dirent *dp;
  size_t plen = strlen(prefix), slen = strlen(suffix), nlen;
  int count = 0;

  if ((dirp = opendir(".")) == NULL) {
    return(-1);
  }
  while ((dp = readdir(dirp)) != NULL) {
    nlen = strlen(dp->d_name);
    if ((strcmp(dp->d_name, ".") == 0) || (strcmp(dp->d_name, "..") == 0)) {
      continue;
    }
    if ((nlen < plen + slen) ||
	(strncmp(dp->d_name, prefix, plen) != 0) ||
	(strcmp(dp->d_name + nlen - slen, suffix) != 0)) {
      continue;
    }
    if (unlink(dp->d_name) == 0) count++;
  }
  (void) closedir(dirp);
  return(count);
}

/* CQ_READ_WORD -- bounded replacement for scanf("%s", buf)
 *
 * Skips white space, then reads one word from the standard input,
 * discarding whatever does not fit.  The white space following the
 * word is left unread, as with scanf().  At end of file the result is
 * the empty string (scanf() would leave the buffer untouched).
 */
int
cq_read_word(char *buf, size_t len)
{
  int ch;
  size_t n = 0;

  if (len == 0) return(0);
  do {
    ch = getchar();
  } while ((ch != EOF) && isspace(ch));
  while ((ch != EOF) && !isspace(ch)) {
    if (n + 1 < len) buf[n++] = (char) ch;
    ch = getchar();
  }
  if (ch != EOF) (void) ungetc(ch, stdin);
  buf[n] = '\0';
  return((int) n);
}

/* CQ_GETPASS -- read a password from the terminal; never NULL */
char *
cq_getpass(void)
{
  char *p = getpass("");

  return((p != NULL) ? p : "");
}

/* ================================================================== */
/* Password hashing                                                    */
/* ================================================================== */

/* A compact SHA-256 (FIPS 180-4), used only when the system crypt()
 * cannot produce the traditional DES hashes (e.g. OpenBSD).          */
typedef struct {
  unsigned long h[8];
  unsigned char buf[64];
  unsigned long long len;
  size_t used;
} SHA256_CTX_CQ;

static const unsigned long sha_k[64] = {
  0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL,
  0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL,
  0x243185beUL, 0x550c7dc3UL, 0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL,
  0xc19bf174UL, 0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
  0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL, 0x983e5152UL,
  0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL,
  0x06ca6351UL, 0x14292967UL, 0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL,
  0x53380d13UL, 0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
  0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL,
  0xd6990624UL, 0xf40e3585UL, 0x106aa070UL, 0x19a4c116UL, 0x1e376c08UL,
  0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL,
  0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
  0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL
};

#define SHA_ROR(x, n)	((((x) >> (n)) | ((x) << (32 - (n)))) & 0xffffffffUL)

static void
sha256_block(SHA256_CTX_CQ *c, const unsigned char *p)
{
  unsigned long w[64], a, b, d, e, f, g, h, cc, t1, t2;
  int i;

  for (i = 0; i < 16; i++) {
    w[i] = ((unsigned long) p[4 * i] << 24) |
      ((unsigned long) p[4 * i + 1] << 16) |
      ((unsigned long) p[4 * i + 2] << 8) | (unsigned long) p[4 * i + 3];
  }
  for (i = 16; i < 64; i++) {
    unsigned long s0 = SHA_ROR(w[i - 15], 7) ^ SHA_ROR(w[i - 15], 18) ^
      (w[i - 15] >> 3);
    unsigned long s1 = SHA_ROR(w[i - 2], 17) ^ SHA_ROR(w[i - 2], 19) ^
      (w[i - 2] >> 10);
    w[i] = (w[i - 16] + s0 + w[i - 7] + s1) & 0xffffffffUL;
  }
  a = c->h[0]; b = c->h[1]; cc = c->h[2]; d = c->h[3];
  e = c->h[4]; f = c->h[5]; g = c->h[6]; h = c->h[7];
  for (i = 0; i < 64; i++) {
    t1 = (h + (SHA_ROR(e, 6) ^ SHA_ROR(e, 11) ^ SHA_ROR(e, 25)) +
	  ((e & f) ^ (~e & g)) + sha_k[i] + w[i]) & 0xffffffffUL;
    t2 = ((SHA_ROR(a, 2) ^ SHA_ROR(a, 13) ^ SHA_ROR(a, 22)) +
	  ((a & b) ^ (a & cc) ^ (b & cc))) & 0xffffffffUL;
    h = g; g = f; f = e; e = (d + t1) & 0xffffffffUL;
    d = cc; cc = b; b = a; a = (t1 + t2) & 0xffffffffUL;
  }
  c->h[0] = (c->h[0] + a) & 0xffffffffUL;
  c->h[1] = (c->h[1] + b) & 0xffffffffUL;
  c->h[2] = (c->h[2] + cc) & 0xffffffffUL;
  c->h[3] = (c->h[3] + d) & 0xffffffffUL;
  c->h[4] = (c->h[4] + e) & 0xffffffffUL;
  c->h[5] = (c->h[5] + f) & 0xffffffffUL;
  c->h[6] = (c->h[6] + g) & 0xffffffffUL;
  c->h[7] = (c->h[7] + h) & 0xffffffffUL;
}

static void
sha256_init(SHA256_CTX_CQ *c)
{
  static const unsigned long iv[8] = {
    0x6a09e667UL, 0xbb67ae85UL, 0x3c6ef372UL, 0xa54ff53aUL,
    0x510e527fUL, 0x9b05688cUL, 0x1f83d9abUL, 0x5be0cd19UL
  };
  memcpy(c->h, iv, sizeof(iv));
  c->len = 0;
  c->used = 0;
}

static void
sha256_update(SHA256_CTX_CQ *c, const unsigned char *p, size_t n)
{
  while (n-- > 0) {
    c->buf[c->used++] = *p++;
    c->len += 8;
    if (c->used == 64) {
      sha256_block(c, c->buf);
      c->used = 0;
    }
  }
}

static void
sha256_final(SHA256_CTX_CQ *c, unsigned char out[32])
{
  unsigned long long bits = c->len;
  unsigned char pad = 0x80;
  int i;

  sha256_update(c, &pad, 1);
  pad = 0;
  while (c->used != 56) sha256_update(c, &pad, 1);
  for (i = 7; i >= 0; i--) {
    unsigned char byte = (unsigned char) (bits >> (8 * i));
    sha256_update(c, &byte, 1);
  }
  for (i = 0; i < 8; i++) {
    out[4 * i] = (unsigned char) (c->h[i] >> 24);
    out[4 * i + 1] = (unsigned char) (c->h[i] >> 16);
    out[4 * i + 2] = (unsigned char) (c->h[i] >> 8);
    out[4 * i + 3] = (unsigned char) c->h[i];
  }
}

/* CQ_CRYPT -- hash a password into the PASSLTH form stored in the data
 *
 * The data files have always stored the first PASSLTH characters of
 * the traditional DES crypt(3) of the password with the salt SALT, so
 * that is used whenever the system provides it.  Where crypt() refuses
 * DES (OpenBSD, some hardened libcrypt builds) a salted, iterated
 * SHA-256 is used instead, formatted the same way.  Never returns
 * NULL, never leaves out unterminated.
 */
void
cq_crypt(char *out, const char *pw)
{
#ifdef CRYPT
  const char *h = crypt(pw, SALT);

  if ((h != NULL) && (h[0] != '*') && (strlen(h) >= PASSLTH) &&
      (strncmp(h, SALT, strlen(SALT)) == 0)) {
    cq_strlcpy(out, h, PASSLTH + 1);
    return;
  }
#endif /* CRYPT */
  {
    static const char b64[] =
      "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    unsigned char dig[32];
    SHA256_CTX_CQ ctx;
    size_t i, salt_len = strlen(SALT);
    int round;

    sha256_init(&ctx);
    sha256_update(&ctx, (const unsigned char *) SALT, salt_len);
    sha256_update(&ctx, (const unsigned char *) pw, strlen(pw));
    sha256_final(&ctx, dig);
    for (round = 0; round < 10000; round++) {
      sha256_init(&ctx);
      sha256_update(&ctx, dig, sizeof(dig));
      sha256_update(&ctx, (const unsigned char *) pw, strlen(pw));
      sha256_final(&ctx, dig);
    }
    cq_strlcpy(out, SALT, PASSLTH + 1);
    for (i = salt_len; i < PASSLTH; i++) {
      out[i] = b64[dig[i] & 0x3f];
    }
    out[PASSLTH] = '\0';
  }
}
