/*
 * Last Modified: 08/10/86
 */
/*
 * Special wizard commands (some of which are also non-wizard commands
 * under strange circumstances)
 */

#include <ctype.h>
#include "rogue.h"
#include "mach_dep.h"
#if defined(attron)
#include <term.h>
#endif attron

/*
 * whatis:
 *	What a certain object is
 */

whatis(what)
struct linked_list *what;
{
    register struct object *obj;
    register int kludge;
    register int print_message = FALSE;

    if (what == NULL) {		/* do we need to ask which one? */
	print_message = TRUE;
	if ((what = get_item("identify", 0)) == NULL)
	    return;
    }
    obj = OBJPTR(what);
    if (print_message)
	ur_free((char *) what);
    obj->o_flags |= ISKNOW;
    switch (obj->o_type) {
        when SCROLL:
	    kludge = TYP_SCROLL;
        when POTION:
	    kludge = TYP_POTION;
	when STICK:
	    kludge = TYP_STICK;
	when RING:
	    kludge = TYP_RING;
	when WEAPON:
	case ARMOR:
	default:
	    kludge = -1;
    }
    if (kludge != -1) {
	know_items[kludge][obj->o_which] = TRUE;
	if (guess_items[kludge][obj->o_which]) {
	    free(guess_items[kludge][obj->o_which]);
	    guess_items[kludge][obj->o_which] = NULL;
	}
    }
    if (print_message)
	msg("%s", inv_name(obj, UPPERCASE));
}

/*
 * teleport:
 *	Bamf the hero someplace else
 */

teleport()
{
    register struct room *new_rp, *old_rp = roomin(&hero);
    register int rm, dir, which;
    coord c;
    bool is_lit = FALSE;	/* For saving room light state */
    bool rand_position = TRUE;

    c = hero;
    mvwaddch(cw, hero.y, hero.x, mvwinch(stdscr, hero.y, hero.x));
    if (is_wearing(R_TELCONTROL)) {
	msg("Where do you wish to teleport to? (* for help)");
	wmove(cw, hero.y, hero.x);
	wrefresh(cw);
	which = (short) readchar();
	while (which != (short)ESCAPE && which != (short)LINEFEED &&
					 which != (short)CARRIAGE_RETURN) {
	    switch(which) {
	    when 'h': c.x--;
	    when 'j': c.y++;
	    when 'k': c.y--;
	    when 'l': c.x++;
	    when 'y': c.x--; c.y--;
	    when 'u': c.x++; c.y--;
	    when 'b': c.x--; c.y++;
	    when 'n': c.x++; c.y++;
	    when '*':
		msg("Use h,j,k,l,y,u,b,n to position cursor, then hit return.");
	    }
	    c.y = max(c.y, 1);
	    c.y = min(c.y, LINES - 3);
	    c.x = max(c.x, 1);
	    c.x = min(c.x, COLS - 1);
	    wmove(cw, c.y, c.x);
	    wrefresh(cw);
	    which = (short) readchar();
	} 
	which = winat(c.y, c.x);
	if ((which == FLOOR || which == PASSAGE || which == DOOR) &&
	    ((ring_value(R_TELCONTROL) == 0 && rnd(10) < 6)
	    || (ring_value(R_TELCONTROL) > 0 && rnd(10) < 9))) {
	    rand_position = FALSE;
	    msg("You attempt succeeds.");
	    hero = c;
	    new_rp = roomin(&hero);
	}
	else msg("Your attempt fails.");
    }
    if (rand_position) {
	register int cnt = 0;
	coord opos;

	opos = hero;
	do {
	    rm = rnd_room();
	    rnd_pos(&rooms[rm], &hero);
	} until(winat(hero.y, hero.x) == FLOOR || ++cnt > 500);
	new_rp = &rooms[rm];
	if (cnt > 500) {
	    hero = opos;
	    new_rp = roomin(&hero);
	}
    }

    /* If hero gets moved, darken old room */
    if (old_rp && old_rp != new_rp) {
	if (!(old_rp->r_flags & ISDARK)) is_lit = TRUE;
	old_rp->r_flags |= ISDARK;	/* Fake darkness */
	light(&c);
	if (is_lit) old_rp->r_flags &= ~ISDARK; /* Restore light state */
    }
    light(&hero);
    mvwaddch(cw, hero.y, hero.x, PLAYER);

    /*
     * turn off ISHELD in case teleportation was done while fighting
     */
    if (on(player, ISHELD)) {
	register struct linked_list *ip, *nip;
	register struct thing *mp;

	turn_off(player, ISHELD);
	hold_count = 0;
	for (ip = mlist; ip; ip = nip) {
	    mp = THINGPTR(ip);
	    nip = next(ip);
	    if (on(*mp, DIDHOLD)) {
		turn_off(*mp, DIDHOLD);
		turn_on(*mp, CANHOLD);
	    }
	    turn_off(*mp, DIDSUFFOCATE);
	}
    }

    extinguish(suffocate);
    player.t_no_move = 0;			/* not trapped anymore */

    count = 0;
    running = FALSE;
    flushout();
    return rm;
}

/*
 * passwd:
 *	see if user knows password
 */

passwd()
{
    register char *sp, c;
    char buf[2*LINELEN], *crypt();

    msg("Wizard's Password:");
    mpos = 0;
    sp = buf;
    while ((c = readchar()) != '\n' && c != '\r' && c != '\033')
	if (c == killchar())
	    sp = buf;
	else if (c == erasechar() && sp > buf)
	    sp--;
	else if (sp < &buf[2*LINELEN - 1])
	    *sp++ = c;
    if (sp == buf)
	return FALSE;
    *sp = '\0';
    return ((sp = crypt(buf, PASSWDSEED)) != NULL && strcmp(PASSWD, sp) == 0);
}

/*
 * pass_key:
 *	The two characters the wizard's password is encrypted with, as
 *	crypt() takes them: with a null after them, which the file the
 *	password is kept in does not hold
 */
char *
pass_key()
{
    static char key[3];

    key[0] = rpass.rp_pkey[0];
    key[1] = rpass.rp_pkey[1];
    key[2] = '\0';
    return key;
}
