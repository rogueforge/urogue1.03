/*
 * Last Modified: 07/27/86
 */
/*
 * save and restore routines
 *
 */

#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include "rogue.h"
#include "mach_dep.h"

typedef struct stat STAT;

extern char version[], *strerror();
#include <errno.h>

STAT sbuf;

struct wb { int w1, w2, w3, w4; };	/* a word, as putword() writes it */
static int wordfail;			/* getword() could not read one */

int sigdie = -1;

/*
 * save_it:
 *	Ask where to save the game, and write it there.  save_game() in
 *	rg.c is the save command, and calls this.
 */
save_it()
{
    register int savefd;
    register int c;
    char buf[2*LINELEN];

    /*
     * get file name
     */
    mpos = 0;
    if (file_name[0] != '\0') {
	msg("Save file (%s)? ", file_name);
	do {
	    c = readchar();
	    if (c == ESCAPE) {
		msg("");
		return(0);
	    }
	} while (c != 'n' && c != 'N' && c != 'y' && c != 'Y');
	mpos = 0;
	if (c == 'y' || c == 'Y')
	    goto gotfile;
    }

    do {
	msg("File name: ");
	mpos = 0;
	buf[0] = '\0';
	if (get_str(buf, cw) == QUIT) {
	    msg("");
	    return FALSE;
	}
	if (buf[0] == '~' && strlen(home) + strlen(buf) < LINELEN) {
	    strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
	    strcpy(buf, home);		/* a file in the home directory */
	    strcat(buf, prbuf);
	}
	strcpy(file_name, buf);
gotfile:
	wclear(hw);
	wmove(hw, LINES-1, 0);
	wrefresh(hw);
	if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(file_name);
	if ((savefd = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400)) == -1)
	    msg(strerror(errno));	/* fake perror() */
    } while (savefd == -1);

    /*
     * Fix keypad?
     */
    if(keypadmode) {
	keypadoff();
    }

    /*
     * write out encrpyted file (after a stat)
     */
    if (save_file(savefd) == FALSE) {
	unlink(file_name);
	if (keypadmode)
	    keypadon();
	msg("Cannot create save file.");
	return(FALSE);
    }
    else return(TRUE);
}

/*
 * automatically save a file.  This is used if a HUP signal is
 * recieved
 */
auto_save(sig)
int sig;
{
    register int savefd;

    /*
     * Code added by Bruce Dautrich on 4/11/84 to
     * increase probability of saving game if two 
     * signals are sent to game. Requires define
     * in rogue.h of a variable called sigdie
     */

    if (sigdie == -1) {
	/*This is first signal*/
	sigdie=sig;
	signal(sig,SIG_IGN);
	goto got1sig;
    } else {
	/*This is second signal*/
	signal(sig,SIG_IGN);
    }

got1sig:
    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse("Sorry, saved game was not played back.");
#ifdef notdef			/* a hangup saved the game */
    if (file_name[0] != '\0' && (savefd = creat(file_name, 0400)) > -1)
	save_file(savefd);
#endif
#if defined(BSD4) && !defined(NCURSES_VERSION)
    (void) TtySetOriginalChars();
#endif
    endwin();
    exit(1);
}

save_file(savefd)
register int savefd;
{
    register bool ok;

    wmove(cw, LINES-1, 0);
    wrefresh(cw);
#ifdef notdef
    fstat(savefd, &sbuf);
    write(savefd, "junk", 5);
    lseek(savefd, 0L, 0);
    encwrite(version, sbrk(0) - version, savefd);
    close(savefd);
#else
    ok = rg_save(savefd);
    return (close(savefd) == 0 && ok);
#endif
}

restore(file, envp)
register char *file;
char **envp;
{
    register int infd;
    extern char **environ;
    register char *sp;
    char buf[2*LINELEN];
    STAT sbuf2;

    makesure();

    /*
     * Reset the effective uid & gid to the real ones.
     */
    seteuid(getuid());
    setegid(getgid());

    if (strcmp(file, "-r") == 0)
	file = file_name;
    if ((infd = open(file, O_RDONLY|O_NONBLOCK)) < 0
	|| fstat(infd, &sbuf2) < 0) {
	perror(file);
	return FALSE;
    }

    fflush(stdout);
    if (encread(buf, strlen(version) + 1, infd) != strlen(version) + 1
	|| strcmp(buf, version) != 0) {
	printf("Sorry, saved game is out of date.\n");
	return FALSE;
    }

    fflush(stdout);
    /*
     * encwrite() puts two words before what it is given, the second
     * of them its length, and one after.  encread() goes by the
     * checksum only when the length is what it read, so a file whose
     * length is not what it holds is refused here.
     */
    lseek(infd, 0L, 0);
    (void) getword(infd);
    if (getword(infd) != sbuf2.st_size - 3 * (long) sizeof (struct wb)) {
	printf("Sorry, saved game is damaged.\n");
	return FALSE;
    }
    lseek(infd, 0L, 0);
    if (!rg_load(infd, (long) sbuf2.st_size - 3 * (long) sizeof (struct wb)))
	return FALSE;
#ifdef notdef
    brk(version + sbuf2.st_size);
    encread(version, (int) sbuf2.st_size, infd);
#endif

    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */

#ifdef notdef
    if (!wizard) {
	if (sbuf2.st_ino != sbuf.st_ino) {
	    printf("Sorry, saved game is not in the same file.\n");
	    return FALSE;
	}
	else if (sbuf2.st_ctime - sbuf.st_ctime > SAVETIME) {
	    printf("(%ld): Sorry, file has been touched.\n",
		(long) (sbuf2.st_ctime - sbuf.st_ctime));
	    return FALSE;
	}
    }
    mpos = 0;
    mvwprintw(cw, 0, 0, "%s: %s", file, ctime(&sbuf2.st_mtime));
#endif

    /*
     * defeat multiple restarting from the same place
     */
    if (!wizard && !rg_checking()) {
	if (sbuf2.st_nlink != 1 || (lstat(file, &sbuf) >= 0
	    && (sbuf.st_mode & S_IFMT) == S_IFLNK)) {
	    printf("Cannot restore from a linked file\n");
	    return FALSE;
	}
    }

#ifdef notdef
#if defined(BSD4) && !defined(NCURSES_VERSION)
    (void) TtyInit();
    (void) TtyGetGameChars();
    (void) TtyMapGameChars();
#endif

#endif

    environ = envp;
    if (file != file_name && strlen(file) < LINELEN)
	strcpy(file_name, file);
#ifdef notdef
    if ((sp = getenv(OPTIONS)) != NULL)
	parse_opts(sp);
    setterm(getenv("TERM"));

    /*
     * Should we turn keypad mode on?
     */
    if(keypadmode) {
	keypadon();
    }

    strcpy(file_name, file);
    setup();
    clearok(curscr, TRUE);
    touchwin(cw);
#if defined(attron)
    cbreak();
    noecho();
    nonl();
#else
#if defined(USGV5)
    /*
     * Sys V curses weirdness
     */
    noecho();
    nonl();
#endif
#endif attron
    srand(getpid());
    playit();
    /*NOTREACHED*/
#else
    return rg_play(file, infd, sbuf2.st_mtime);
#endif
}

/*****************************************************************
 *
 *           encwrite, encread: encoded read/write routines
 *
 * The encwrite/encread routines implement a synchronous stream Vernam
 * cipher using a linear congruential random number generator to
 * simulate a one-time pad.  The random seed is encoded and stored in
 * the file using data diffusion (putword,getword).
 *
 * Usage:
 *	encwrite (start, size, outfd);
 *	unsigned char *start; int size; int outfd;
 *
 *	encread (start, size, infd);
 *	unsigned char *start; int size; int infd;
 *
 * HISTORY
 *
 * 07-May-86  Michael Laman (laman) at NCR Rancho Bernardo
 *	Modified for UltraRogue.  Removed all uses of standard I/O from
 *	data encryption routines.  This is most portable solution around
 *	a bug of limiting how many times a game may be saved.
 *
 * 03-Mar-85  Michael Mauldin (mlm) at Carnegie-Mellon University
 *	Modified for UltraRogue.  Allowed multiple encwrites to a file by
 *	removing lseek calls and computing checksum while reading.
 *
 * 20-Dec-82  Michael Mauldin (mlm) at Carnegie-Mellon University
 *	Created as a replacement for the encwrite/encread in
 *	Rogue 5.2, which are very easily broken.
 *
 *****************************************************************/

/* Constants for key generation */
# define OFFSET		667818
# define MODULUS	894871
# define MULT		2399
# define ENCHAR		((unsigned char) ((seed= ((seed*MULT+OFFSET)%MODULUS)) >> 10))

/* Constants for checksumming */
# define INITCK		1232531
# define CKMOD		6506347

/*****************************************************************
 * Encwrite: write a buffer to a file using data encryption
 *****************************************************************/

encwrite (start, size, outfd)
register unsigned char *start;
int size;
int outfd;
{
  register unsigned char *buf_p, *end_p;
  register int cksum = INITCK, seed, ch;
  register int cnt;
  char buffer[512 * 20];

  srand (time ((long *) 0) + getpid () + getuid ());	/* Build a random seed */
  seed = (rand () & 0x7fff);
  
  if (putword (seed, outfd) != sizeof (struct wb)	/* Write the random seed */
      || putword (size, outfd) != sizeof (struct wb))	/* Write the file length */
    return 0;

# ifdef DEBUG
  fprintf (stderr, "Encwrite: size %ld, seed %ld.\n", size, seed);
# endif

  /* Now checksum, encrypt, and write out the buffer. */
  while (size)
  {
    buf_p = (unsigned char *) buffer;
    cnt = min(size, sizeof buffer);
    end_p = (unsigned char *) &buffer[cnt];
    while(buf_p < end_p) {
	cksum = ((cksum << 8) + (ch = *start++)) % CKMOD;
	*buf_p++ = ch ^ ENCHAR;
    }
    if(write(outfd, buffer, cnt) != cnt)
	return 0;
    size -= cnt;
  }

  if (putword (cksum, outfd) != sizeof (struct wb))	/* Write out the checksum */
    return 0;

# ifdef DEBUG
  fprintf (stderr, "Checksum is %ld.\n", cksum);
# endif
  return 1;
}

/*****************************************************************
 * Encread: read a block of encrypted text from a file descriptor
 *****************************************************************/

encread (start, size, infd)
register unsigned char *start;
int size;
int infd;
{ register int cksum = INITCK, seed, length, cnt, ch;
  int stored, getword();

  wordfail = 0;
  seed = getword (infd); 
  stored = getword (infd);  
  if (wordfail)					/* The file cannot be read */
    return (-1);

# ifdef DEBUG
  fprintf (stderr, "Encread: size %ld, seed %ld, stored %ld.\n", 
	   size, seed, stored);
# endif
  
  if ((length = read (infd, start, (int) min (size, stored))) > 0)
  { for (cnt = length; cnt--; ) 
    { ch = (unsigned char) (*start++ ^= ENCHAR);
      cksum = ((cksum << 8) + ch) % CKMOD;
    }
  
    if ((length == stored) && (getword (infd) != cksum))
    {
# ifdef DEBUG
      fprintf (stderr, "Computed checksum %ld is wrong.\n", cksum);
# else
      fprintf (stderr, "Sorry, file has been touched.\n");
# endif
      while (length--) *--start = '\0';		/* Zero the buffer */
    }
  }
  
  return (length);
}

/*****************************************************************
 * putword: Write out an encoded int word
 *****************************************************************/

putword (word, file)
int word;
int file;
{ struct wb w;

  w.w1 = rand ();  
  w.w2 = rand ();  
  w.w3 = rand ();  
  w.w4 = w.w1 ^ w.w2 ^ w.w3 ^ word;
  
  return write (file, (char *) &w, sizeof w);
}

/*****************************************************************
 * getword: Read in an encoded int word
 *****************************************************************/

getword (fd)
int fd;
{ struct wb w;
  
  register int n;

  if ((n = read (fd, (char *) &w, sizeof w)) == sizeof w)
    return (w.w1 ^ w.w2 ^ w.w3 ^ w.w4);
  if (n < 0)
    wordfail = 1;
  return (0);
}
