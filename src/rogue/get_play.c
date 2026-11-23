/*
 * Last Modified: 09/16/86
 */
/*
 * Procedures for saving and retrieving a characters
 * starting attributes, armour, and weapon.
 * New addition to version 1.3 by S. A. Hester  11/8/83
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <ctype.h>
#include "rogue.h"

#define	I_STR		0
#define	I_INTEL		1
#define	I_WISDOM	2
#define	I_DEXT		3
#define	I_CONST		4
#define	I_CHARISMA	5
#define	I_HPT		6
#define	I_POWER		7
#define	I_CTYPE		8
#define	MAXPATT		9	/* Total Number of above defines. */
#define	MAXPDEF		10	/* Maximum number of pre-defined chars */

static int def_array[MAXPDEF][MAXPATT];	/* Pre-def'd chars */

char *which_class();

/*
 * def_put:
 *	Put the pre-rolled characters in def_text[] as text, two hex
 *	digits to a number, which is how a saved game holds them: it is
 *	played back with the characters there were when it started, and
 *	not with those that are in the file by then.  Return FALSE if
 *	there is a number that does not fit.
 */
static
def_put()
{
	register int i, j;

	for (i = 0; i < MAXPDEF; i++)
	    for (j = 0; j < MAXPATT; j++) {
		if (def_array[i][j] < 0 || def_array[i][j] > 255)
		    return(FALSE);
		sprintf(&def_text[i][2 * j], "%02x", def_array[i][j]);
	    }
	return(TRUE);
}

/*
 * def_get:
 *	Take the pre-rolled characters back from def_text[].  Return
 *	FALSE if what is there is not what def_put() writes, or names
 *	a class that the game does not have.
 */
static
def_get()
{
	register int i, j, k, n;
	register char *sp;

	for (i = 0; i < MAXPDEF; i++) {
	    if (strlen(def_text[i]) != 2 * MAXPATT)
		return(FALSE);
	    for (j = 0, sp = def_text[i]; j < MAXPATT; j++) {
		for (k = n = 0; k < 2; k++, sp++)
		    if (*sp >= '0' && *sp <= '9')
			n = n * 16 + *sp - '0';
		    else if (*sp >= 'a' && *sp <= 'f')
			n = n * 16 + *sp - 'a' + 10;
		    else
			return(FALSE);
		def_array[i][j] = n;
	    }
	    if (def_array[i][I_CTYPE] >= C_MONSTER)
		return(FALSE);
	}
	return(TRUE);
}

geta_player()
{

	char char_file[2*LINELEN];		/* Where the file should be! */
	struct	stat	stbuf, st2buf;
	int	fd;
	char	pbuf[2*LINELEN];
	short    i;

	strcpy(char_file,home);
	strcat(char_file, ROGDEFS);

	/*
	 * A saved game being played back has the characters with it
	 */
	if (rg_playing()) {
	    if (def_text[0][0] == '\0')
		return FALSE;
	    if (!def_get())
		rg_refuse("Sorry, saved game is damaged.");
	    goto gotdefs;
	}

	if ((fd = open(char_file, 0)) < 0)
	    return FALSE;

	fstat(fd, &stbuf);
	read(fd, (char *)&(st2buf.st_ino), sizeof(st2buf.st_ino));
	read(fd, (char *)&(st2buf.st_nlink), sizeof(st2buf.st_nlink));
	read(fd, (char *)&(st2buf.st_ctime), sizeof(st2buf.st_ctime));
	read(fd, (char *)&(st2buf.st_dev), sizeof(st2buf.st_dev));

	/*
	 * Now check to see if the player tried to alter it.
	 */
	if (stbuf.st_ino != st2buf.st_ino ||
	    stbuf.st_nlink != 1 ||
	    ((stbuf.st_ctime - st2buf.st_ctime) > 25 )) {
		return FALSE;
	}

	/*
	 * It's OK.  Get the info!
	 */
	encread((char *)def_array, sizeof(def_array), fd);
	close(fd);
	if (!def_put() || !def_get()) {	/* not one the game wrote */
	    memset((char *)def_array, 0, sizeof(def_array));
	    memset((char *)def_text, 0, MAXPDEF * sizeof(def_text[0]));
	    return FALSE;
	}
 
gotdefs:
	wclear(hw);
	touchwin(hw);

	print_stored();
	mvwaddstr(hw,0,0,"Do you wish to select a character? ");
	wrefresh(hw);
	if (readchar() != 'y')	return FALSE;
	do {
	    wmove(hw, LINES - 1, 0);
	    wclrtoeol(hw);
	    mvwaddstr(hw,0,0,"Enter the number of a pre-defined character: ");
	    wclrtoeol(hw);
	    wrefresh(hw);
	    get_str(pbuf, hw);
	    i = atoi(pbuf) - 1;
	    if (i < 0 || i > MAXPDEF-1) {
		wstandout(hw);
		mvwaddstr(hw,1,0,"Please use the range 1 to");
		wprintw(hw," %d.",MAXPDEF);
		wstandend(hw);
		wclrtoeol(hw);
		wrefresh(hw);
	    }
	    else if (def_array[i][I_STR] == 0) {
		wstandout(hw);
		mvwaddstr(hw,1,0,"Please enter the number of a known character: ");
		wstandend(hw);
		wclrtoeol(hw);
	    }
	    else {
		mvwaddstr(hw,1,0,"");
		wclrtoeol(hw);
	    }
	} while (i < 0 || i > MAXPDEF-1 || def_array[i][I_STR] == 0);

	/* Set some global ones things */
	pstats.s_str = def_array[i][I_STR];
	pstats.s_intel = def_array[i][I_INTEL];
	pstats.s_wisdom = def_array[i][I_WISDOM];
	pstats.s_dext = def_array[i][I_DEXT];
	pstats.s_const = def_array[i][I_CONST];
	pstats.s_charisma = def_array[i][I_CHARISMA];
	pstats.s_hpt = def_array[i][I_HPT];
	pstats.s_power = def_array[i][I_POWER];
	player.t_ctype = char_type = def_array[i][I_CTYPE];
	max_stats = pstats;
	return TRUE;
}


puta_player()
{

	char char_file[2*LINELEN];		/* Where the file should be! */
	register int	fd;
	struct	stat	stbuf;
	char	pbuf[2*LINELEN];
	char	*class;
	short   i;

	strcpy(char_file,home);
	strcat(char_file, ROGDEFS );

	class = which_class(player.t_ctype);
	sprintf(pbuf, "You have a %s with the following attributes:",class);
	mvwaddstr(hw,2,0,pbuf);
	wclrtoeol(hw);
	sprintf(pbuf, "Int: %d Str: %d Wis: %d Dex: %d Con: %d Cha: %d Pow: %d Hpt: %d",
	    pstats.s_intel,
	    pstats.s_str,
	    pstats.s_wisdom,
	    pstats.s_dext,
	    pstats.s_const,
	    pstats.s_charisma,
	    pstats.s_power,
	    pstats.s_hpt);
	mvwaddstr(hw,3,0,"");
	wclrtoeol(hw);
	mvwaddstr(hw,4,0,pbuf);
	wclrtoeol(hw);
	mvwaddstr(hw,5,0,"");
	wclrtoeol(hw);
	mvwaddstr(hw,0,0,"Would you like to save this character?");
	wclrtoeol(hw);
	wrefresh(hw);
	if(readchar() != 'y')
	    return(TRUE);

	do {
	    mvwaddstr(hw,0,0,"Overwrite which number? ");
	    wclrtoeol(hw);
	    wrefresh(hw);
	    get_str(pbuf, hw);
	    i = atoi(pbuf) - 1;
	    if (i < 0 || i > MAXPDEF-1) {
		wstandout(hw);
		mvwaddstr(hw,1,0,"Use the range 1 to");
		wprintw(hw," %d!",MAXPDEF);
		wstandend(hw);
		wclrtoeol(hw);
		wrefresh(hw);
	    }
	} while (i < 0 || i > MAXPDEF-1);
	/* Set some global stuff */
	def_array[i][I_STR] = pstats.s_str;
	def_array[i][I_INTEL] = pstats.s_intel;
	def_array[i][I_WISDOM] = pstats.s_wisdom;
	def_array[i][I_DEXT] = pstats.s_dext;
	def_array[i][I_CONST] = pstats.s_const;
	def_array[i][I_CHARISMA] = pstats.s_charisma;
	def_array[i][I_HPT] = pstats.s_hpt;
	def_array[i][I_POWER] = pstats.s_power;
	def_array[i][I_CTYPE] = player.t_ctype;

	/*
	 * OK. Now let's write this stuff out!  A saved game being played
	 * back wrote it when it was first played.  The key that is waited
	 * for when the file cannot be written is not one of the game's,
	 * and the random numbers, which encwrite() starts again, are put
	 * back where they were.
	 */
	if (rg_playing())
	    return(TRUE);
	rg_pause();
	if ((fd = creat(char_file, 0644)) < 0) {
	    sprintf(pbuf,"I can't seem to open/create %s", char_file);
	    mvwaddstr(hw,5,5,pbuf);
	    mvwaddstr(hw,6,5,"However I'll let you play it anyway!");
	    mvwaddstr(hw, LINES - 1, 0, spacemsg);
	    wrefresh(hw);
	    wait_for(' ');
	    rg_unpause("");
	    return(TRUE);
	}
	fstat(fd, &stbuf);
	write(fd, (char *)&(stbuf.st_ino), sizeof(stbuf.st_ino));
	write(fd, (char *)&(stbuf.st_nlink), sizeof(stbuf.st_nlink));
	write(fd, (char *)&(stbuf.st_ctime), sizeof(stbuf.st_ctime));
	write(fd, (char *)&(stbuf.st_dev), sizeof(stbuf.st_dev));
	encwrite((char *)def_array, sizeof(def_array), fd);
	close(fd);
	rg_unpause("");
	return TRUE;
}

do_getplayer()
{
    if (char_type == C_NOTSET)
	do {
	    /* See what type character will be */
	    mvwaddstr(hw,3,0, "[a] Fighter\t[b] Paladin\t[c] Ranger\n[d] Cleric\t[e] Druid\t[f] Magician\n[g] Illusionist\t[h] Thief\t[i] Assasin\t[j] Ninja");
	    mvwaddstr(hw, 0, 0, "What character class do you desire? ") ;
	    wrefresh(hw) ;
	    char_type = readchar() - 'a';
	    if (char_type < C_FIGHTER || char_type >= C_MONSTER) {
		wstandout(hw);
		mvwaddstr(hw, 1, 0, "Please enter a letter from a - j");
		wstandend(hw);
		wclrtoeol(hw);
		wrefresh(hw);
	    }
	    else {
		mvwaddstr(hw, 1, 0, "");
		wclrtoeol(hw);
	    }
	} while (char_type < C_FIGHTER || char_type >= C_MONSTER);
    player.t_ctype = char_type ;
}

print_stored()
{
	register int i;
	char	*class;
	char	pbuf[2*LINELEN];

	wstandout(hw);
	mvwaddstr(hw,9,0,"YOUR CURRENT CHARACTERS:");
	wstandend(hw);
	wclrtoeol(hw);
	for(i=0;i<MAXPDEF;i++) {
	    if(def_array[i][I_STR]) {
		class = which_class(def_array[i][I_CTYPE]);
		sprintf(pbuf, "%d. (%s): Int: %d Str: %d Wis: %d Dex: %d Con: %d Cha: %d Pow: %d Hpt: %d",
			    i+1,
			  class,
		    def_array[i][I_INTEL],
		    def_array[i][I_STR],
		    def_array[i][I_WISDOM],
		    def_array[i][I_DEXT],
		    def_array[i][I_CONST],
		    def_array[i][I_CHARISMA],
		    def_array[i][I_POWER],
		    def_array[i][I_HPT]);
		mvwaddstr(hw,11+i,0,pbuf);
	    }
	    else {
		sprintf(pbuf, "%d.  ### NONE ###", i+1);
		mvwaddstr(hw,11+i,0,pbuf);
	    }
	}
}

char *
which_class(c_class)
int c_class;
{
	char	*class;

	switch(c_class) {
	    when C_FIGHTER:
		class = "fighter";
	    when C_MAGICIAN:
		class = "magician";
	    when C_CLERIC:
		class = "cleric";
	    when C_THIEF:
		class = "thief";
	    when C_PALADIN:
	        class = "paladin";
	    when C_RANGER:
	        class = "ranger";
	    when C_DRUID:
	        class = "druid";
	    when C_ILLUSION:
	        class = "illusionist";
	    when C_ASSASIN:
	        class = "assasin";
	    when C_NINJA:
	        class = "ninja";
	    otherwise:
		class = "monster";
	}
	return(class);
}
