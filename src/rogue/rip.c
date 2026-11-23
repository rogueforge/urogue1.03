/*
 * Last Modified: 08/05/86
 */
/*
 * File for the fun ends
 * Death or a total win
 *
 */

#include <signal.h>
#include <ctype.h>
#include <string.h>
#include <sys/types.h>
#include <sys/resource.h>
#include <fcntl.h>
#include <pwd.h>
#include "rogue.h"
#include "mach_dep.h"
#include "score.h"
#include "death.h"
#if defined(RTU2) || defined(USGV5)
#include <time.h>
#else
#include <sys/time.h>
#endif

#define RN (((seed = seed*11109+13849) & 0x7fff) >> 1)

static char *rip[] = {
"                       __________",
"                      /          \\",
"                     /    REST    \\",
"                    /      IN      \\",
"                   /     PEACE      \\",
"                  /                  \\",
"                  |                  |",
"                  |                  |",
"                  |    killed by     |",
"                  |                  |",
"                  |       1980       |",
"                 *|     *  *  *      | *",
"         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______",
    0
};

char	*killname();

/*
 * end_term:
 *	A SIGTERM that comes while the game is ending ends what is left
 *	of it, not the process: the player is no longer asked for
 *	anything, and the score is written as if the player had gone on
 */
static void
end_term(sig)
int sig;
{
    static int null = -1;

    if (sig == 0)			/* set up, ready for the signal */
	null = open("/dev/null", O_RDONLY);
    else
    {
	term_seen = TRUE;
	if (null >= 0)
	    dup2(null, 0);		/* every read from now on ends */
    }
}

/*
 * end_on_term:
 *	From here on, let a SIGTERM end the game's waits instead of the
 *	game, and let a hangup go by: once the terminal is gone the
 *	waits end on the end of the input.  An interrupt or a quit
 *	signal goes by too: the game is not asked to quit once it is
 *	over.  It is called by everything that ends a game, before the
 *	first wait for the player.
 */
end_on_term()
{
    struct sigaction sa;
    static bool done = FALSE;

    if (done)
	return;
    done = TRUE;
    end_term(0);
    memset((char *) &sa, 0, sizeof sa);
    sa.sa_handler = end_term;		/* without SA_RESTART: reads end */
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, (struct sigaction *) NULL);
    signal(SIGHUP, SIG_IGN);
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);
}

int term_seen = FALSE;

/*
 * death:
 *	Do something really fun when he dies
 */

death(monst)
register short monst;
{
    register char **dp = rip, *killer;
    register struct tm *lt;
    time_t date;
    char buf[80];
    struct tm *localtime();

    if (is_wearing(R_RESURRECT) || rnd(wizard ? 3 : 67) == 0) {
	int die = TRUE;
	char *why = "";

	if (resurrect-- == 0) 
	    why = "You've run out of lives.";
	else if (!save_resurrect(ring_value(R_RESURRECT)))
	    why = "Your attempt to return from the grave fails.";
	else {
	    register struct linked_list *item;
	    register struct linked_list *next_item;
	    register struct object *obj;
	    register int rm, flags, cnt;
	    coord pos;

	    die = FALSE;
	    msg("You feel sudden warmth and then nothingness.");
	    teleport();
	    if (ring_value(R_RESURRECT) > 1 && rnd(10)) {
		pstats.s_hpt = 2 * pstats.s_const;
		pstats.s_const = max(pstats.s_const - 1, 3);
	    }
	    else {
		for (item=pack; item!=NULL; item=next_item) {
		    obj = OBJPTR(item);
		    if (obj->o_flags & ISOWNED || obj->o_flags & ISPROT) {
			next_item = next(item);
			continue;
		    }
		    flags = obj->o_flags;
		    obj->o_flags &= ~ISCURSED;
		    if (obj == cur_armor)
			cur_armor = NULL;
		    dropcheck(obj);
		    obj->o_flags = flags;
		    next_item = next(item);
		    rem_pack(obj);
		    item = make_item(obj);
		    if (obj->o_type == ARTIFACT)
			has_artifact &= ~(1 << obj->o_which);
		    cnt = 0;
		    do {
			rm = rnd_room();
		        rnd_pos(&rooms[rm], &pos);
		    } until (winat(pos.y, pos.x) == FLOOR || ++cnt > 500);
		    if (cnt > 500)
			pos = hero;
		    obj->o_pos = pos;
		    add_obj(item, obj->o_pos.y, obj->o_pos.x);
		}
		pstats.s_hpt = pstats.s_const;
		pstats.s_const = max(pstats.s_const - roll(2,2), 3);
	    }
	    chg_str(roll(1,4), TRUE, FALSE);
	    pstats.s_lvl = max(pstats.s_lvl, 1);
	    no_command += 2 + rnd(4);
	    if (on(player, ISHUH))
		lengthen(unconfuse, rnd(8)+HUHDURATION);
	    else
		fuse(unconfuse, 0, rnd(8)+HUHDURATION, AFTER);
	    turn_on(player, ISHUH);
	    light(&hero);
	}
	if (die) {
	    end_on_term();
	    if (mpos) {			/* as msg() would, but with rg_space() */
		wmove(cw, 0, mpos);
		waddstr(cw, morestr);
		wrefresh(cw);
		rg_space();
		mpos = 0;
	    }
	    msg(why);
	    wmove(cw, mpos, 0);
	    waddstr(cw, morestr);
	    wrefresh(cw);
	    rg_space();
	}
	else
	    return;
    }
    end_on_term();			/* the hero is not coming back */
    time(&date);
    lt = localtime(&date);
    clear();
    wclear(cw);
    move(8, 0);
    while (*dp)
	printw("%s\n", *dp++);
    mvaddstr(14, 28-((strlen(whoami)+1)/2), whoami);
    sprintf(buf, "%d+%ld Points", pstats.s_lvl, pstats.s_exp );
    mvaddstr(15, 28-((strlen(buf)+1)/2), buf);
    killer = killname(monst);
    mvaddstr(17, 28-((strlen(killer)+1)/2), killer);
    mvaddstr(18, 26, (sprintf(prbuf, "%4d", 1900 + lt->tm_year), prbuf));
    move(LINES-1, 0);
    idenpack();
    wrefresh(cw);
    refresh();
    if (in_flight != NULL)	/* what killed him is still in the air */
	discard(in_flight);
    score((long) pstats.s_exp, pstats.s_lvl, KILLED, monst);
    exit(0);
}

/*
 * go_on:
 *	Wait for the player under the tombstone or the quit, and show
 *	the pack, if packend says how the game ended.  It is called
 *	once the score is written, so that a signal at a prompt cannot
 *	keep the score from being recorded.
 */
static
go_on(packend, gold)
char *packend;
int gold;
{
    if (packend != NULL) {
	noecho();
	nl();
	mvaddstr(LINES - 1, 0, retstr);
	refresh();
	fgets(prbuf, 2*LINELEN, stdin);
	showpack(packend, gold);
    }

    /*
     * Should we return the terminal's keypad mode to
     * numeric mode?
     */
    if(keypadmode) {
	keypadoff();
    }
}

/*
 * score -- figure score and post it.
 */

/* VARARGS2 */
score(amount, lvl, flags, monst)
long amount;
short monst;
int flags;
int lvl;
{
    static struct sc_ent {
	int sc_lvl;
	long sc_score;
	char sc_name[76];
	long sc_gold;
	int sc_flags;
	int sc_level;
	int sc_uid;
	short sc_artifacts;
	short sc_monster;
    } top_ten[10];
    register struct sc_ent *scp;
    register int i;
    bool unread, locked = TRUE;
    char *why = "could not be read";
    register struct sc_ent *sc2;
    register char *killer;
    register int fd;
    static char *reason[] = {
	"killed",
	"quit",
	"a winner",
	"a total winner"
    };
    int	endit();
    char *packend = NULL;
    int gold = purse;
    extern int fd_score;
    struct passwd *pp, *getpwuid();
    sigset_t held, oheld;


    end_on_term();
    if (!rg_result(amount, flags, monst))
	mvaddstr(LINES - 2, 0, "Sorry, no record of this game could be written.");
    signal(SIGHUP, SIG_IGN);
#if defined(BSD4) && !defined(NCURSES_VERSION)
    (void) TtySetOriginalChars();
#endif
#if defined(attron)
    if (flags != SCOREIT) {
	nocbreak();
	nl();
    }
#else
#if defined(USGV3) || defined(USGV5) || defined(RTU2)
    noraw();
    nl();
#endif
#endif attron
    if (flags != WINNER && flags != TOTAL && flags != SCOREIT) {
	if (flags == CHICKEN)
	    packend = "when you quit";
	else
	    packend = "at your untimely demise";
	purse += pack_worth();		/* the pack is sold for the score */
    }

    /*
     * Open file and read list
     */

    if (fd_score < 0)
    {
	signal(SIGINT, byebye);
	go_on(packend, gold);
	return;
    }

    for (scp = top_ten; scp < &top_ten[10]; scp++)
    {
	scp->sc_lvl = 0L;
	scp->sc_score = 0L;
	for (i = 0; i < 76; i++)
	    scp->sc_name[i] = rnd(255);
	scp->sc_gold = 0L;
	scp->sc_flags = RN;
	scp->sc_level = RN;
	scp->sc_monster = RN;
	scp->sc_artifacts = 0;
	scp->sc_uid = RN;
    }

    /*
     * Hold a hangup or a terminate back until the table is written:
     * each would cut one of hold_sc()'s waits short, and a few of
     * them would have it give up the score file as kept locked.
     */
    sigemptyset(&held);
    sigaddset(&held, SIGHUP);
    sigaddset(&held, SIGTERM);
    sigprocmask(SIG_BLOCK, &held, &oheld);
    if (!waswizard)
	locked = hold_sc(fd_score);	/* closing the file lets it go */
    i = encread((char *) top_ten, sizeof top_ten, fd_score);
    unread = i < 0;			/* a table not read is not written */
    if (!locked && !unread)		/* nor is one another game holds */
    {
	unread = TRUE;
	why = "was kept locked";
    }
    for (scp = sc2 = top_ten; scp < &top_ten[10]; scp++)
	if ((char *) (scp + 1) - (char *) top_ten <= i && scp->sc_score != 0
	    && scp->sc_flags >= 0 && scp->sc_flags <= 3
	    && scp->sc_monster >= D_CLUMSY && scp->sc_monster <= nummonst + 2)
		*sc2++ = *scp;
    while (sc2 < &top_ten[10]) {
	sc2->sc_lvl = 0;
	sc2->sc_uid = RN;
	sc2++->sc_score = 0;
    }
    /*
     * Insert player in list if need be
     */
    if (!waswizard && !unread)
    {
	struct	sc_ent	*sc3;
	int uid = getuid();
	char name[3*LINELEN];
	for (scp = top_ten; scp < &top_ten[10]; scp++) {
	    if ( lvl > scp->sc_lvl)
		break;
	    if ( lvl == scp->sc_lvl && amount > scp->sc_score)
		break;
	    else if(scp->sc_uid == uid)
		scp = &top_ten[9];
	}
	if (scp < &top_ten[10])
	{
	    for(sc3 = scp; sc3 < &top_ten[10]; sc3++)
		if(sc3->sc_uid == uid){
		    for (sc2 = sc3; sc2 < &top_ten[9]; sc2++)
			*sc2 = *(sc2 + 1);
		    top_ten[9].sc_score = 0L;
		    for (i = 0; i < 76; i++)
			top_ten[9].sc_name[i] = rnd(255);
		    top_ten[9].sc_gold = 0L;
		    top_ten[9].sc_flags = RN;
		    top_ten[9].sc_level = RN;
		    top_ten[9].sc_monster = RN;
		    top_ten[9].sc_artifacts = 0;
		    top_ten[9].sc_uid = RN;
		    sc3--;
		}
	    for (sc2 = &top_ten[9]; sc2 > scp; sc2--)
		*sc2 = *(sc2-1);
	    scp->sc_lvl = lvl;
	    scp->sc_score = amount;
	    scp->sc_gold = purse;
	    scp->sc_uid = getuid();
	    strcpy(name, whoami);
	    if ((pp = getpwuid(scp->sc_uid)) == NULL) {
		sprintf(prbuf, " (%d)", scp->sc_uid);
		strcat(name, prbuf);
	    }
	    else {
		sprintf(prbuf, " (%s)", pp->pw_name);
		if (strcmp(name, pp->pw_name))
		    strcat(name, prbuf);
	    }
	    sprintf(prbuf, " %s", 
			cnames[player.t_ctype][min(pstats.s_lvl,11) - 1]);
	    strcat(name, prbuf);
	    strncpy(scp->sc_name, name, 75);
	    scp->sc_name[75] = '\0';
	    scp->sc_flags = flags;
	    if (flags == WINNER || flags == TOTAL)
		scp->sc_level = max_level;
	    else
		scp->sc_level = level;
	    scp->sc_monster = monst;
	    scp->sc_artifacts = picked_artifact;
	}
    }
    put_scores((char *) top_ten, sizeof top_ten, fd_score,
	!waswizard && !unread);
    sigprocmask(SIG_SETMASK, &oheld, (sigset_t *) NULL);
    signal(SIGINT, byebye);		/* an interrupt may end it now */
    go_on(packend, gold);		/* the table is written: wait now */
    signal(SIGINT, SIG_DFL);
    if (flags != SCOREIT)
    {
	mvaddstr(LINES - 1, 0, retstr);
	refresh();
	fflush(stdout);
	fgets(prbuf, 2*LINELEN, stdin);
    }
    if (flags != SCOREIT) {
	clear();
	refresh();
	endwin();
    }
    /*
     * Print the list
     */
    if (unread)
	printf("\nThe score file %s, and %s.\n", why,
	    waswizard ? "is left as it is" : "this score is not in it");
    printf("\nTop Ten Adventurers:\nRank\tScore\tGold\t\tName\n");
    for (scp = top_ten; scp < &top_ten[10]; scp++) {

	if (scp->sc_score) {
	    scp->sc_name[75] = '\0';
	    for (i = 0; scp->sc_name[i] != '\0'; i++)
		if (scp->sc_name[i] < ' ' || scp->sc_name[i] > '~')
		    scp->sc_name[i] = '?';
	    printf("%d\t%d+%ld\t%ld\t%s:\n", (int) (scp - top_ten) + 1,
		scp->sc_lvl,
		scp->sc_score, 
		scp->sc_gold, 
		scp->sc_name);
	    if (scp->sc_artifacts) {
		char things[60];
		int  i;
		bool first = TRUE;

		things[0] = '\0';
		for (i = 0; i <= maxartifact; i++) {
		    if (scp->sc_artifacts & (1 << i)) {
			if (strlen(things))
			    strcat(things, ", ");
			if (first) {
			    strcat(things, "retrieved ");
			    first = FALSE;
			}
			if (55 - strlen(things) < strlen(arts[i].ar_name)) {
			    printf("\t\t\t%s\n", things);
			    things[0] = '\0';
		        }
			strcat(things, arts[i].ar_name);
		    }
		}
		if (strlen(things)) 
		    printf("\t\t\t%s,", things);
		putchar('\n');
	    }
	    printf("\t\t\t%s on level %d", 
		reason[scp->sc_flags], scp->sc_level);
	    if (scp->sc_flags == 0) {
		printf(" by");
		killer = killname(scp->sc_monster);
		printf(" %s", killer);
	    }
	    putchar('\n');
	}
    }
    if(!prscore) {
    	putchar('\n');
    	printf(retstr);
    	fflush(stdout);
    	fgets(prbuf, 2*LINELEN, stdin);
    }
}

/*
 * put_scores:
 *	Update the list file: write the table back over the score file,
 *	if it has changed, and close the file, which lets go of the lock.
 */
put_scores(table, size, fd, changed)
char *table;
unsigned int size;
int fd;
int changed;
{
    struct rlimit lim;
    sigset_t set, oset;

    if (changed
	&& !(getrlimit(RLIMIT_FSIZE, &lim) == 0
	    && lim.rlim_cur < size + 12 * sizeof (int)))
    {
	sigemptyset(&set);
	sigaddset(&set, SIGINT);
	sigaddset(&set, SIGHUP);
	sigaddset(&set, SIGTERM);
	sigaddset(&set, SIGQUIT);
	sigprocmask(SIG_BLOCK, &set, &oset);
	lseek(fd, 0L, 0);
	encwrite(table, size, fd);
	sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
    }
    close(fd);
}

/*
 * hold_sc:
 *	Lock the score file.  The lock goes when the file is closed.
 *	Return TRUE if the file could be locked.
 */
hold_sc(fd)
int fd;
{
    register int cnt;
    static struct flock fl;

    fl.l_type = F_WRLCK;
    for (cnt = 0; fcntl(fd, F_SETLK, &fl) < 0; cnt++)
    {
	if (cnt == 10)
	    return FALSE;
	sleep(1);
    }
    return TRUE;
}

total_winner()
{
    register struct linked_list *item;
    register struct object *obj;
    register int worth, oldpurse;
    register char c;
    struct linked_list *bag = NULL;

    end_on_term();
    clear();
    standout();
    addstr("                                                               \n");
    addstr("  @   @               @   @           @          @@@  @     @  \n");
    addstr("  @   @               @@ @@           @           @   @     @  \n");
    addstr("  @   @  @@@  @   @   @ @ @  @@@   @@@@  @@@      @  @@@    @  \n");
    addstr("   @@@@ @   @ @   @   @   @     @ @   @ @   @     @   @     @  \n");
    addstr("      @ @   @ @   @   @   @  @@@@ @   @ @@@@@     @   @     @  \n");
    addstr("  @   @ @   @ @  @@   @   @ @   @ @   @ @         @   @  @     \n");
    addstr("   @@@   @@@   @@ @   @   @  @@@@  @@@@  @@@     @@@   @@   @  \n");
    addstr("                                                               \n");
    addstr("     Congratulations, you have made it to the light of day!    \n");
    standend();
    addstr("\nYou have joined the elite ranks of those who have \n");
    addstr("escaped the Dungeons of Doom alive.  You journey home \n");
    addstr("and sell all your loot at a great profit.\n");
    addstr("The White Council approves the recommendation of\n");
    if (player.t_ctype == C_FIGHTER)
	addstr("the fighters guild and appoints you Lord Protector\n");
    else if (player.t_ctype == C_ASSASIN)
	addstr("the assassins guild and appoints you Master Murderer\n");
    else if (player.t_ctype == C_NINJA)
	addstr("the ninja guild and appoints you Shogun\n");
    else if (player.t_ctype == C_ILLUSION)
	addstr("the illusionists guild and appoints you Master Wizard\n");
    else if (player.t_ctype == C_MAGICIAN)
	addstr("the magicians guild and appoints you Master Wizard\n");
    else if (player.t_ctype == C_CLERIC)
	addstr("the temple priests and appoints you Master of the Flowers\n");
    else if (player.t_ctype == C_DRUID)
	addstr("the temple priests and appoints you Master of the Flowers\n");
    else if (player.t_ctype == C_RANGER)
	addstr("the rangers guild and appoints you Master Ranger\n");
    else if (player.t_ctype == C_PALADIN)
	addstr("the paladins guild and appoints you Master Paladin\n");
    else if (player.t_ctype == C_THIEF) {
	addstr("the thieves guild under protest and appoints you\n");
	addstr("Master of the Highways\n");
    }
    addstr("of the Land Between the Mountains.\n");
    mvaddstr(LINES - 1, 0, spacemsg);
    refresh();
    rg_space();
    clear();
    idenpack();
    oldpurse = purse;
    mvaddstr(0, 0, "   Worth  Item");
    for (c = 'a', item = pack; item != NULL; c++, item = next(item)) {
	obj = OBJPTR(item);
	worth = get_worth(obj);
	purse += worth;
	if (obj->o_type == ARTIFACT && obj->o_which == TR_PURSE) 
	    bag = obj->art_stats.t_art;
	mvprintw(c - 'a' + 1, 0, "%c) %8d  %s", c, 
		worth, inv_name(obj, UPPERCASE));
    }
    if (bag != NULL) {
	mvaddstr(LINES - 1, 0, morestr);
	refresh();
	rg_space();
	clear();
	mvprintw(0, 0, "Contents of the Magic Purse of Yendor:\n");
	for (c = 'a', item = bag; item != NULL; c++, item = next(item)) {
	    obj = OBJPTR(item);
	    worth = get_worth(obj);
	    whatis(item);
	    purse += worth;
	    mvprintw(c - 'a' + 1, 0, "%c) %8d %s\n", c, 
			worth, inv_name(obj, UPPERCASE));
	}
    }
    mvprintw(c - 'a' + 1, 0,"   %6d  Gold Pieces          ", oldpurse);
    refresh();
    if (has_artifact == 255) 
	score((long) pstats.s_exp, pstats.s_lvl, TOTAL, 0);
    else
	score((long) pstats.s_exp, pstats.s_lvl, WINNER, 0);
    exit(0);
}

char *
killname(monst)
register short monst;
{
    static char mons_name[80];

    if (monst >= 0) {
	switch (monsters[monst].m_name[0]) {
	    case 'a':
	    case 'e':
	    case 'i':
	    case 'o':
	    case 'u':
		sprintf(mons_name, "an %s", monsters[monst].m_name);
		break;
	    default:
		sprintf(mons_name, "a %s", monsters[monst].m_name);
	}
	return(mons_name);
    }
    else
	switch (monst) {
	    case D_ARROW:
		return "an arrow";
	    case D_DART:
		return "a dart";
	    case D_BOLT:
		return "a bolt";
	    case D_POISON:
		return "poison";	/* Cursed healing potion */
	    case D_POTION:
		return "a cursed potion";
	    case D_PETRIFY:
		return "petrification";
	    case D_SUFFOCATION:
		return "suffocation";
	    case D_INFESTATION:
		return "a parasite";
	    case D_DROWN:
		return "drowning";
	    case D_FALL:
		return "falling";
	    case D_FIRE:
		return "slow boiling in oil";
	    case D_SPELLFUMBLE:
		return "a botched spell";
	    case D_DRAINLIFE:
		return "a drain life spell";
	    case D_ARTIFACT:
		return "an artifact of the gods";
	    case D_GODWRATH:
		return "divine retribution";
	    case D_CLUMSY:
		return "excessive clumsyness";
	}
}

/*
 * showpack:
 *	Display the contents of the hero's pack
 */
showpack(howso, oldpurse)
char *howso;
int oldpurse;
{
	reg char *iname;
	reg int cnt, worth, ch, total;
	reg struct linked_list *item;
	reg struct object *obj;
	struct linked_list *bag = NULL;

	cnt = 1;
	clear();
	mvprintw(0, 0, "Contents of your pack %s:\n",howso);
	ch = 0;
	total = 0;
	for (item = pack; item != NULL; item = next(item)) {
		obj = OBJPTR(item);
		worth = get_worth(obj);
		whatis(item);
		total += worth;
		if (obj->o_type == ARTIFACT && obj->o_which == TR_PURSE)
			bag = obj->art_stats.t_art;
		iname = inv_name(obj, UPPERCASE);
		mvprintw(cnt, 0, "%d) %s\n",ch,iname);
		ch += 1;
		if (++cnt > LINES - 5 && next(item) != NULL) {
			cnt = 1;
			mvaddstr(LINES - 1, 0, morestr);
			refresh();
			rg_space();
			clear();
		}
	}
	if (bag != NULL) {
		mvaddstr(LINES - 1, 0, morestr);
		refresh();
		rg_space();
		clear();
		cnt = 1;
		ch = 0;
		mvprintw(0, 0, "Contents of the Magic Purse of Yendor %s:\n",
			howso);
		for (item = bag; item != NULL; item = next(item)) {
			obj = OBJPTR(item);
			worth = get_worth(obj);
			whatis(item);
			total += worth;
			mvprintw(cnt, 0, "%d) %s\n", ch, inv_name(obj, UPPERCASE));
			ch += 1;
			if (++cnt > LINES - 5 && next(item) != NULL) {
				cnt = 1;
				mvaddstr(LINES - 1, 0, morestr);
				refresh();
				rg_space();
				clear();
			}
		}
	}
	mvprintw(cnt + 1,0,"Carrying %d gold pieces", oldpurse);
	mvprintw(cnt + 2,0,"Carrying objects worth %d gold pieces", total);
	refresh();
}

/*
 * pack_worth:
 *	What the hero's pack, and the Magic Purse of Yendor in it, are
 *	worth, as showpack() counts it
 */
pack_worth()
{
	reg int total;
	reg struct linked_list *item;
	reg struct object *obj;
	struct linked_list *bag = NULL;

	total = 0;
	for (item = pack; item != NULL; item = next(item)) {
		obj = OBJPTR(item);
		total += get_worth(obj);
		if (obj->o_type == ARTIFACT && obj->o_which == TR_PURSE)
			bag = obj->art_stats.t_art;
	}
	for (item = bag; item != NULL; item = next(item))
		total += get_worth(OBJPTR(item));
	return total;
}

void
byebye()
{
    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse("Sorry, saved game was not played back.");
    if (!isendwin()) {
	endwin();
    }
    printf("\n");
#if defined(BSD4) && !defined(NCURSES_VERSION)
    (void) TtySetOriginalChars();
#endif
    exit(0);
}

/*
 * save_resurrect: 
 *	chance of resurrection according to modifed D&D probabilities
 */
save_resurrect(bonus)
int bonus;
{
    register need, adjust;

    adjust = pstats.s_const + bonus - luck;
    if (adjust > 17)
	return TRUE;
    else if (adjust < 14)
	need = 5 * (adjust + 5);
    else
	need = 90 + 2 * (adjust - 13);
    return (roll(1, 100) < need);
}
