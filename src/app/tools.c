/* SD2Cloud -- the tools (SELECT on the main screen): what the program has besides the cards and their backups. For
 * now, the templates: sets of saves kept on the microSD, to be put into cards (the device makes a new game's card
 * empty; a template gives it the saves every card should have, as the network settings). The list of them; one of
 * them open, shown as a card is (its saves in the browser's grid); making one, by marking saves on the cards; and
 * putting one into a card. */
#include "app.h"

/* what was done, said in a box until a button is pressed: a title and, under it, a line and a warning (NULL = none) */
static void report(u32 color, const char *title, const char *line, const char *warning)
{
    dlg_new(color, title);
    if (line)
        dlg_line(FONT_TEXT, COLOR_TEXT, 0, line);
    if (warning)
        dlg_line(FONT_TEXT, COLOR_WARN, 0, warning);
    dlg_buttons(BUTTON_CROSS, T_BACK, 0, 0);
    dlg_show();
    wait_button(PAD_CROSS | PAD_CIRCLE, 0);
    sound_play(SND_BACK);
}

/* ------------------------------------------------------------ a name, typed */

/* 1 = name is a name the template can have (self = the template being renamed, NULL = a new one); 0 = circle */
static int ask_name(char name[TPL_NAME + 1], const template_t *self)
{
    for (;;) {
        int r;
        if (!keyboard(T(T_TPL_NAME), name, TPL_NAME + 1))
            return 0;
        if ((r = template_name_check(name, self)) == TPL_OK)
            return 1;
        message_wait(0, NULL, COLOR_WARN, T(r == TPL_ERR_TAKEN ? T_TPL_TAKEN : T_TPL_BAD_NAME));
    }
}

/* ------------------------------------------------------------ the marked saves
 *
 * A template is made of saves marked on the cards (mark_saves, in marks.c). */

/* The marked saves into a template, each as a .psu written and read back (one the template has of the same folder
 * is replaced: replace = 0 leaves those out). Returns how many went in; failed = how many couldn't be copied */
static int marks_into(template_t *t, int replace, int *failed)
{
    int i, n = 0;
    *failed = 0;
    card_work(marks.save[0].card, 0, T(T_TPL_COPYING), 1);
    for (i = 0; i < marks.n; i++) {
        if (!replace && template_find_save(t, marks.save[i].s.folder) >= 0)
            continue;
        ui_lock();
        current = marks.save[i].card;
        currentN = i + 1;
        totalN = marks.n;
        ui_unlock();
        upload_screen(i, marks.n);
        if (template_add(t, marks.save[i].card->path, marks.save[i].s.folder) == MCFS_OK)
            n++;
        else
            (*failed)++;
    }
    upload_screen(marks.n, marks.n);
    card_work_done();
    return n;
}

/* ------------------------------------------------------------ one template, open
 *
 * Shown as a card is: its saves in the browser's grid (saves.c), under its name. X on a save: its page, from where
 * it is taken out of the template. Triangle: what can be done with the template. */

static card_t tplCard;      /* stands for the template on the screen of saves */
static template_t *tplOpen;

/* (brwIcon) a save's icon, from its .psu */
static int tpl_icon(const save_view_t *v, buffer_t *iconsys, buffer_t *ico)
{
    char path[400];
    mcfs_psu_t info;
    int i = tplOpen ? template_find_save(tplOpen, v->s.folder) : -1;
    if (i < 0)
        return -1;
    template_path(tplOpen, i, path, sizeof(path));
    return mcfs_psu_info(path, &info, iconsys, ico) == MCFS_OK && ico->len ? 0 : -1;
}

/* the template on the screen of saves, as it is now */
static void tpl_show(int cursor)
{
    static mcfs_save_t list[TPL_SAVES];
    int i;
    memset(list, 0, sizeof(list));
    for (i = 0; i < tplOpen->n; i++) {
        snprintf(list[i].folder, sizeof(list[i].folder), "%s", tplOpen->saves[i].folder);
        list[i].when = tplOpen->saves[i].when;
    }
    ui_scene(scene_frame);   /* nothing of the list on screen while it changes */
    ui_lock();
    memset(&tplCard, 0, sizeof(tplCard));
    snprintf(tplCard.base, sizeof(tplCard.base), "%s", tplOpen->name);
    snprintf(tplCard.id, sizeof(tplCard.id), "template %s", tplOpen->name);
    ui_unlock();
    brwIcon = tpl_icon;
    browser_fill(&tplCard, list, tplOpen->n, cursor);
    ui_lock();
    if (tplOpen == template_main())   /* the main one says so, before what it has */
        snprintf(brw.note, sizeof(brw.note), "%s - ", T(T_TPL_MAIN));
    else
        brw.note[0] = 0;
    snprintf(brw.note + strlen(brw.note), sizeof(brw.note) - strlen(brw.note), T(T_TPL_SUMMARY), tplOpen->n,
             (int)((tplOpen->bytes + 1023) / 1024));
    brw.emptyText = T_TPL_EMPTY;
    brw.legend[0] = (legend_t){BUTTON_CIRCLE, T(T_BACK)};
    brw.legend[1] = (legend_t){BUTTON_CROSS, T(T_OPEN)};
    brw.legend[2] = (legend_t){BUTTON_TRIANGLE, T(T_OPTIONS)};
    brw.nLegend = 3;
    ui_unlock();
    browser_scene();
}

/* X on a save of the template: its page, as a card's save has one. 1 = it was taken out */
static int tpl_save_page(int i)
{
    static const int options[] = {T_TPL_REMOVE};
    char name[100], t[300];
    save_view_t *v = &brw.saves[i];
    int k = template_find_save(tplOpen, v->s.folder);
    if (k < 0)
        return 0;
    save_page(v, tplOpen->name, tplOpen->saves[k].bytes, options, 1);
    while (save_page_choice()) {
        save_name(v, name, sizeof(name));
        snprintf(t, sizeof(t), T(T_TPL_REMOVE_ASK), name);
        if (!confirm(t, NULL, T_TPL_REMOVE_YES))
            continue;
        if (template_remove(tplOpen, k) == 0)
            return 1;
        message_wait(0, NULL, COLOR_ERROR, T(T_ERR_MC_WRITE));
    }
    return 0;
}

/* -------- putting it into a card: the saves the card lacks, never over one it has */

static struct {
    card_t *to;
    save_view_t view;      /* the save on its way, for the screen: its icon and its name */
    int card, cards;       /* which card this is of how many, when it goes into more than one (cards 0 = into one) */
} ap;

/* (template_apply) the next save: the screen shows it */
static int apply_before(const template_t *t, int i)
{
    buffer_t iconsys = {0}, ico = {0};
    char path[400];
    mcfs_psu_t info;
    icon_t *ic = NULL, *old = ap.view.icon;
    template_path(t, i, path, sizeof(path));
    if (mcfs_psu_info(path, &info, &iconsys, &ico) == MCFS_OK && ico.len)
        ic = icon_load(&iconsys, &ico);
    buf_free(&iconsys);
    buf_free(&ico);
    ui_lock();
    memset(&ap.view, 0, sizeof(ap.view));
    snprintf(ap.view.s.folder, sizeof(ap.view.s.folder), "%s", t->saves[i].folder);
    ap.view.icon = ic;
    ap.view.tried = 1;
    save_title(&ap.view, ic);
    ui_unlock();
    save_into(ap.to, &ap.view, T_TPL_APPLYING);   /* (from here on nothing shows the icon of the save before) */
    ui_lock();
    icon_free(old);
    if (ap.cards) {
        currentN = ap.card;
        totalN = ap.cards;
    }
    ui_unlock();
    return 0;
}

static void apply_done(void)
{
    save_into_done();
    ui_lock();
    icon_free(ap.view.icon);
    ap.view.icon = NULL;
    ui_unlock();
}

/* a card's root folder, as it was when the card was last read (read now, for a card that wasn't) */
static const char *root_of(card_t *c)
{
    if (!c->rootSig[0])
        mcfs_root_signature(c->path, c->rootSig);
    return c->rootSig;
}

/* Does another card have the same root folder as that one? (Two cards with nothing in them do.) The card in the
 * device is told from the others by its root folder: with a twin, which of the two the device is on isn't known.
 * (A numbered card the sd2psx names by its number) */
static int has_twin(const card_t *c)
{
    card_t *own = &cards[c - cards];
    int i;
    if (cardTold && c->type == TYPE_NORMAL)
        return 0;
    for (i = 0; i < nCards; i++)
        if (&cards[i] != c && (!cardTold || cards[i].type != TYPE_NORMAL) && !strcmp(root_of(&cards[i]), root_of(own)))
            return 1;
    return 0;
}

/* is the device using that card right now, for sure? Its file can't be touched then: it is changed through the slot.
 * (The card in use is the one find_active found, when no other card could be taken for it) */
static int in_slot(const card_t *c) { return activeCard >= 0 && &cards[activeCard] == c && !has_twin(c); }

#define TPL_LEFT (-100)   /* a card left as it was: the device may be using it, and wasn't moved off it */

/* how many saves of a template a card lacks: in its file or, for the card the device is using, in the slot (-1 = it
 * can't be told) */
static int card_lacks(const card_t *c, const template_t *t)
{
    unsigned char lacks[TPL_SAVES];
    int i, n = 0, has;
    if (!in_slot(c))
        return template_lacking(t, c->path, lacks, NULL, NULL);
    for (i = 0; i < t->n; i++) {
        if ((has = mc_has_folder(mc_slot(), t->saves[i].folder)) < 0)
            return -1;
        n += !has;
    }
    return n;
}

/* before each of a card's saves the template's takes the place of: with the safety copies on, a copy of it; and, on the
 * screen of a save on its way (template_into's show), that save */
static int tplShow;
static int update_before(const template_t *t, int i)
{
    safety_save(ap.to, t->saves[i].folder, 0);
    return tplShow ? apply_before(t, i) : 0;
}

/* A template into a card: the saves the card lacks or, with replace, the template's in place of the ones the card
 * has in another version (and none it lacks). In the card's file; or, for the card the device is using, through the slot, as a game would
 * write them. show = on the screen of a save on its way. MCFS_* (or TPL_LEFT); put = how many saves were written */
static int template_into(const template_t *t, card_t *c, int replace, int show, int *put)
{
    char path[400];
    int i, has, r = MCFS_OK, port = mc_slot();
    *put = 0;
    ap.to = c;
    if (!in_slot(c)) {
        int synced, resolved;
        /* (the device is asked, and what the PS2 sees in the slot compared with this card: it is moved off this one
         * if it has to be) */
        if (card_free(c, NULL))
            return TPL_LEFT;
        cards_recheck(c);   /* (as it is now: synced or not, before the template's saves) */
        synced = c->status == ST_UP_TO_DATE || c->status == ST_NO_BACKUP;
        resolved = c->resolved;
        tplShow = show;
        if (replace)   /* (update_before: with the safety copies on, each of the card's own first) */
            r = template_update(t, c->path, update_before, show ? save_progress : NULL, put);
        else
            r = template_apply(t, c->path, show ? apply_before : NULL, show ? save_progress : NULL, put);
        cards_recheck(c);
        if (*put)   /* a template's saves are no change to send: a card that was synced still is */
            card_keep_synced(c, synced, resolved);
        card_back();
        return r;
    }
    for (i = 0; i < t->n && r == MCFS_OK; i++) {
        if ((has = mc_has_folder(port, t->saves[i].folder)) < 0)
            r = MCFS_ERR_IO;
        else if (replace ? has : !has) {
            if (show) {
                apply_before(t, i);
                save_into_fixed();   /* (nothing tells how far it is, and it can't be given up) */
            }
            template_path(t, i, path, sizeof(path));
            if (has) {   /* (the card's own kept aside, and back in its place if the template's can't go in) */
                static card_t of;   /* (with the safety copies on: the card's own, read through the slot, first) */
                char slot[8];
                snprintf(slot, sizeof(slot), "mc%d:", port);
                of = *c;
                snprintf(of.path, sizeof(of.path), "%s", slot);
                safety_save(&of, t->saves[i].folder, 0);
                r = mcfs_replace_save(NULL, path, t->saves[i].folder, slot, NULL);
            } else
                r = mc_put_save(port, path);
            if (r == MCFS_OK)
                (*put)++;
        }
    }
    log_msg("template %s into %s, through the slot: %d save(s), %d", t->name, c->id, *put, r);
    return r;
}

/* -------- the cards a template is for: the main template is every game card's and OPL VMC's, and any template can
 * also be a game's */

static int gameCards[MAX_CARDS];   /* the cards a template is about to be put into (indexes in cards[]) */

/* how many cards match those TYPE_* flags */
static int has_kind(int kinds)
{
    int i, n = 0;
    for (i = 0; i < nCards; i++)
        n += (cards[i].type & kinds) != 0;
    return n;
}

/* is that card one the template is for? */
static int card_of(const template_t *t, const card_t *c)
{
    if (c->type == TYPE_VMC)
        return t == template_main();
    return c->type == TYPE_GAMEID && (t == template_main() || template_has_game(t, c->folder));
}

/* how many saves a card lacks of its templates, all together (-1 = it has no template, or it can't be told) */
static int card_lacks_its(const card_t *c)
{
    const template_t *list[TPL_MAX];
    int k, n = 0, m, count = templates_of_game(c->folder, list);
    for (k = 0; k < count; k++) {
        if ((m = card_lacks(c, list[k])) < 0)
            return -1;
        n += m;
    }
    return count ? n : -1;
}

/* Into gameCards: the cards of those kinds that lack saves of that template (its = only the cards it is for); or, with
 * no template, the ones that lack saves of their own templates and aren't settled (and one that lacks nothing is
 * settled, from now on). Returns how many */
static int cards_lacking(const template_t *t, int its, int kinds)
{
    int i, n = 0, k, changed = 0;
    for (i = 0; i < nCards; i++) {
        card_t *c = &cards[i];
        if (!(c->type & kinds))
            continue;
        if (t) {
            if ((!its || card_of(t, c)) && card_lacks(c, t) > 0)
                gameCards[n++] = i;
        } else if (!templates_settled(c->id, c->folder)) {
            if ((k = card_lacks_its(c)) > 0)
                gameCards[n++] = i;
            else if (k == 0) {
                templates_settle(c->id, c->folder);
                changed = 1;
            }
        }
    }
    if (changed)
        templates_save();
    return n;
}

/* which TYPE_* kinds are present among the first n entries of gameCards[] */
static int list_kinds(int n)
{
    int i, kinds = 0;
    for (i = 0; i < n; i++)
        kinds |= cards[gameCards[i]].type;
    return kinds;
}

/* The n cards of gameCards get that template, or (t NULL) each one its own templates, one card after the other on
 * the screen of a save on its way; replace = the template's saves also take the place of the card's that differ.
 * Circle gives up what is left. What happened is said at the end */
static void cards_get(const template_t *t, int n, int replace)
{
    const template_t *list[TPL_MAX];
    char got[100], left[100];
    int i, k, count, put, r, changed = 0, failed = 0;
    cancelLatched = 0;
    for (i = 0; i < n; i++) {
        card_t *c = &cards[gameCards[i]];
        int total = 0;
        list[0] = t;
        count = t ? 1 : templates_of_game(c->folder, list);
        ap.card = i + 1;
        ap.cards = n;
        for (k = 0, r = MCFS_OK; k < count && r == MCFS_OK; k++) {
            r = template_into(list[k], c, replace, 1, &put);
            total += put;
        }
        changed += total > 0;
        if (r == MCFS_ERR_CANCELLED)
            break;
        failed += r != MCFS_OK;
        if ((c->type == TYPE_GAMEID || c->type == TYPE_VMC) && r == MCFS_OK && card_lacks_its(c) == 0)
            templates_settle(c->id, c->folder);
    }
    apply_done();
    ap.cards = 0;
    templates_save();
    snprintf(got, sizeof(got), T(replace ? T_TPL_UPDATED_N : T_TPL_GAMES_GOT), changed);
    snprintf(left, sizeof(left), T(T_TPL_GAMES_LEFT), failed);
    report(failed ? COLOR_WARN : COLOR_OK, got, NULL, failed ? left : NULL);
}

/* "All game cards" / "All OPL VMCs" (or both when setting the default template): every card of those kinds that lacks
 * saves of the template gets them (its = only the cards the template is for), once the user agrees. quiet = nothing is
 * said when there is nothing to do */
static void template_to_cards(template_t *t, int quiet, int its, int kinds)
{
    char s[300], f[100];
    int n, gotKinds, total = has_kind(kinds);
    if (!t->n || !total) {
        if (!quiet)
            message_wait(0, NULL, COLOR_WARN, T(!t->n ? T_TPL_EMPTY : kinds == TYPE_VMC ? T_TPL_NO_VMCS : T_TPL_NO_GAME_CARDS));
        return;
    }
    message(0, NULL, COLOR_TEXT,
            T(kinds == TYPE_GAMEID ? T_TPL_CHECKING : kinds == TYPE_VMC ? T_TPL_CHECKING_VMCS : T_TPL_CHECKING_ALL));
    find_active();
    if (!(n = cards_lacking(t, its, kinds))) {
        if (!quiet)
            message_wait(0, NULL, COLOR_OK,
                         T(kinds == TYPE_GAMEID ? T_TPL_GAMES_NONE : kinds == TYPE_VMC ? T_TPL_VMCS_NONE : T_TPL_BOTH_NONE));
        return;
    }
    gotKinds = list_kinds(n);
    snprintf(s, sizeof(s), T(gotKinds == TYPE_VMC ? T_TPL_VMCS_ASK : gotKinds == TYPE_GAMEID ? T_TPL_GAMES_ASK : T_TPL_BOTH_ASK),
             t->name);
    snprintf(f, sizeof(f), T(T_TPL_GAMES_N), n);
    if (confirm(s, f, T_TPL_APPLY))
        cards_get(t, n, 0);
}

/* "Update existing saves": on every card of those kinds (game cards or OPL VMCs), the saves of the template that a
 * card already has in another version give way to the template's. The only thing here that writes over a save, never
 * over one that isn't the template's, and it says so before */
static void template_update_kind(template_t *t, int kinds)
{
    char s[300];
    int i, n = 0;
    for (i = 0; i < nCards; i++)
        if (cards[i].type & kinds)
            gameCards[n++] = i;
    if (!t->n || !n) {
        message_wait(0, NULL, COLOR_WARN, T(!t->n ? T_TPL_EMPTY : kinds == TYPE_VMC ? T_TPL_NO_VMCS : T_TPL_NO_GAME_CARDS));
        return;
    }
    snprintf(s, sizeof(s), T(kinds == TYPE_VMC ? T_TPL_UPDATE_VMCS_ASK : T_TPL_UPDATE_ASK), t->name);
    if (!confirm(s, T(T_TPL_UPDATE_NOTE), T_TPL_UPDATE_YES))
        return;
    find_active();
    cards_get(t, n, 1);
}

/* When the program opens: the game cards and OPL VMCs that lack saves of their templates and aren't settled (the card
 * the device made for a new game, or a new VMC, is one). Said once, with the three things to do about it: put them
 * there now, later, or never for those cards */
int templates_startup(void)
{
    char s[300], names[200] = "";
    int i, n, gotKinds;
    u32 b;
    if (!templates_in_use())
        return 0;
    templates_scan();
    if (!(n = cards_lacking(NULL, 0, TYPE_GAMEID | TYPE_VMC)))
        return 0;
    gotKinds = list_kinds(n);
    for (i = 0; i < n && i < 3; i++) {   /* which ones: the first few, by their games or VMC names */
        const card_t *c = &cards[gameCards[i]];
        snprintf(names + strlen(names), sizeof(names) - strlen(names), "%s%s", i ? ", " : "",
                 c->type == TYPE_VMC ? c->base : game_of(c));
    }
    if (n > 3)
        snprintf(names + strlen(names), sizeof(names) - strlen(names), "...");
    log_msg("templates: %d %s lack saves of their templates", n,
            gotKinds == TYPE_GAMEID ? "game card(s)" : gotKinds == TYPE_VMC ? "VMC(s)" : "card(s)");
    snprintf(s, sizeof(s), T(gotKinds == TYPE_GAMEID ? T_TPL_WARN : gotKinds == TYPE_VMC ? T_TPL_WARN_VMC : T_TPL_WARN_BOTH), n);
    dlg_new(COLOR_TITLE, s);
    dlg_line(FONT_SMALL, COLOR_DIM, 0, names);
    dlg_buttons(BUTTON_CIRCLE, T_LATER, BUTTON_CROSS, T_TPL_APPLY);
    dlg_button(BUTTON_SQUARE, T_TPL_NO_WARN);
    next.wide = 1;
    dlg_show();
    b = wait_button(PAD_CROSS | PAD_CIRCLE | PAD_SQUARE, 0);
    if (b & PAD_CROSS) {
        sound_play(SND_CONFIRM);
        cards_get(NULL, n, 0);
    } else if (b & PAD_SQUARE) {
        sound_play(SND_CONFIRM);
        for (i = 0; i < n; i++)
            templates_settle(cards[gameCards[i]].id, cards[gameCards[i]].folder);
        templates_save();
    } else
        sound_play(SND_BACK);
    return n;
}

/* a template's options: is any card it is for settled (with its saves, or by the user's "Don't warn")? */
static int settled_any(const template_t *t)
{
    int i;
    for (i = 0; i < nCards; i++)
        if (card_of(t, &cards[i]) && templates_settled(cards[i].id, cards[i].folder))
            return 1;
    return 0;
}

/* "Re-enable warnings": what is settled about the cards the template is for is let go of, and they are looked into at
 * once: the warning of the start, for the ones that lack saves of their templates. The template that was open is the
 * same one after it (template_scan doesn't move it) */
static void warn_again(const template_t *t)
{
    char name[TPL_NAME + 1];
    int i, kinds = 0;
    snprintf(name, sizeof(name), "%s", t->name);
    for (i = 0; i < nCards; i++)
        if (card_of(t, &cards[i])) {
            kinds |= cards[i].type;
            templates_unsettle(cards[i].id);
        }
    templates_save();
    message(0, NULL, COLOR_TEXT,
            T(kinds == TYPE_VMC ? T_TPL_CHECKING_VMCS : kinds == TYPE_GAMEID ? T_TPL_CHECKING : T_TPL_CHECKING_ALL));
    if (!templates_startup())
        message_wait(0, NULL, COLOR_OK,
                     T(kinds == TYPE_VMC ? T_TPL_VMCS_NONE : kinds == TYPE_GAMEID ? T_TPL_GAMES_NONE : T_TPL_BOTH_NONE));
    tplOpen = template_find(name);
}

/* After a game, with nobody at the controller (the automatic sync): the game cards and OPL VMCs about to be sent get
 * the saves they lack of their templates, each in its own file. A game card isn't the one in the device by then: OPL
 * has it back on the BootCard, or on the card from before the game. A game card's file is only written when that is
 * sure: the card the device is on is known, the PS2 sees in the slot the root folder that card's file has, and this
 * card's file has another. An OPL VMC is never in the device's slot, so it doesn't depend on active_sure. Any doubt
 * leaves a card as it is, for the warning when the program is next opened. Nothing here may hold the way back to OPL:
 * whatever goes wrong is only logged.
 * alone = IGR with no sync to do (turned off, or no Google account): the templates are still put in, into the game
 * cards and OPL VMCs that are new or changed. The cards weren't read for a sync then: only the ones templates may be
 * for are */
int templates_wanted(void) { return !cfg.no_tpl_after_game && templates_in_use(); }

void templates_after_game(int alone)
{
    const template_t *list[TPL_MAX];
    char seen[65], file[65];
    int i, k, n = 0, count, put, total, r, changed = 0, needActive = 0, hasVmc = 0, sure = 0;
    if (!templates_wanted())
        return;
    templates_scan();
    for (i = 0; i < nCards; i++) {
        card_t *c = &cards[i];
        if ((c->type != TYPE_GAMEID && c->type != TYPE_VMC) || !templates_of_game(c->folder, list) ||
            templates_settled(c->id, c->folder))
            continue;
        if (alone)
            cards_recheck(c);
        if (alone ? c->status == ST_NEW || c->status == ST_CHANGED : is_selected(c, 0)) {
            gameCards[n++] = i;
            needActive |= c->type == TYPE_GAMEID;
            hasVmc |= c->type == TYPE_VMC;
        }
    }
    if (!n)
        return;
    if (needActive) {
        find_active();
        sure = active_sure(seen);
        if (!sure)
            log_msg("templates: after the game, %d card(s) left as they are: which card the device is on isn't sure", n);
    }
    if (!sure && !hasVmc)
        return;
    message(COLOR_TITLE, T(T_IGR_TITLE), COLOR_DIM, T(T_TPL_APPLYING));
    for (i = 0; i < n; i++) {
        card_t *c = &cards[gameCards[i]];
        if (c->type != TYPE_VMC && (!sure || mcfs_root_signature(c->path, file) != 0 || !strcmp(seen, file))) {
            if (sure)
                log_msg("templates: after the game, %s left as it is: it may be the card in the device", c->id);
            continue;
        }
        count = templates_of_game(c->folder, list);
        for (k = 0, total = 0, r = MCFS_OK; k < count && r == MCFS_OK; k++) {
            r = template_apply(list[k], c->path, NULL, NULL, &put);
            total += put;
        }
        log_msg("templates: after the game, %s got %d save(s) (%d)", c->id, total, r);
        if (total)
            cards_recheck(c);   /* what is sent is the card as it is now */
        if (r == MCFS_OK) {
            templates_settle(c->id, c->folder);
            changed = 1;
        }
    }
    if (changed)
        templates_save();
}

/* A game card or OPL VMC made in SD2Cloud: the saves of its templates go into it too, as into a card the device made
 * for a new game, and it is settled */
void templates_new_card(card_t *c, int show)
{
    const template_t *list[TPL_MAX];
    int k, count, put, total = 0, r = MCFS_OK;
    if (!c || (c->type != TYPE_GAMEID && c->type != TYPE_VMC) || !templates_in_use())
        return;
    templates_scan();
    if (!(count = templates_of_game(c->folder, list)))
        return;
    cancelLatched = 0;
    ap.cards = 0;
    for (k = 0; k < count && r == MCFS_OK; k++) {
        r = template_into(list[k], c, 0, show, &put);
        total += put;
    }
    if (show)
        apply_done();
    log_msg("templates into the new card %s: %d save(s) (%d)", c->id, total, r);
    if (r == MCFS_OK) {
        templates_settle(c->id, c->folder);
        templates_save();
    }
}

/* a template is made the main one, or stops being it */
static void template_toggle_main(template_t *t)
{
    char s[300];
    int was = t == template_main();
    template_set_main(was ? NULL : t);
    if (templates_save() != 0) {
        message_wait(0, NULL, COLOR_ERROR, T(T_ERR_MC_WRITE));
        return;
    }
    log_msg("templates: %s is %s the main one", t->name, was ? "no longer" : "now");
    if (was)
        return;
    snprintf(s, sizeof(s), T(T_TPL_MAIN_NOW), t->name);
    message_wait(0, NULL, COLOR_OK, s);
    template_to_cards(t, 1, 0, TYPE_GAMEID | TYPE_VMC);
}

/* -------- a list whose rows are marked, the selected row's card drawn big on the right: the games a template is for
 * (the folders of game cards), or the cards it goes into. X marks and unmarks the row under the cursor (and held, the
 * rows the cursor moves onto: drag_moved), square all of them at once (none, or all again when none is) */

static struct {
    int n, cursor, top;
    int title, start;                      /* (start: START's text, when it ends the list; 0 = it doesn't) */
    const char *(*text)(int i, char *buf);
    const card_t *(*card)(int i);          /* the card drawn on the right */
    int (*on)(int i);                      /* is the i-th marked? */
    int (*set)(int i, int on);             /* the i-th marked (1) or not (0): 1 = it changed (drag_moved's too) */
    int (*count)(void);                    /* "Selected: N" */
} ml;

static int ml_any(void)
{
    int i;
    for (i = 0; i < ml.n; i++)
        if (ml.on(i))
            return 1;
    return 0;
}

static void scene_marklist(float t)
{
    char s[64];
    int i, n = ml.count();
    look_space();
    look_frame();
    ui_alpha(look_fade(t));
    rowsWide = 236;   /* (a game's name is longer than a card's: up to where the big card's picture starts) */
    list_rows(ml.n, ml.cursor, ml.top, ml.text, NULL);
    rowsWide = 0;
    for (i = ml.top; i < ml.n && i < ml.top + LIST_ROWS; i++)   /* a green tick before each marked row */
        if (ml.on(i))
            look_tick(LIST_X + 2, ROW_Y0 + (i - ml.top) * LIST_ROW_H + ui_line_height(FONT_TEXT) / 2.0f + 1);
    {
        legend_t l[4] = {{BUTTON_CIRCLE, T(T_BACK)}, {BUTTON_CROSS, T(T_MIGRATE_MARK)},
                         {BUTTON_SQUARE, T(ml_any() ? T_MIGRATE_ALL_OFF : T_MIGRATE_ALL_ON)}, {BUTTON_START, T(ml.start)}};
        look_legend(l, ml.start ? 4 : 3, 0);
    }
    look_title(CARD_CX, 82, T(ml.title), 1);
    draw_card_picture(ml.card(ml.cursor), NULL, ui_clock());
    snprintf(s, sizeof(s), T(T_PICKED_N), n);
    ui_text_center(FONT_TEXT, CARD_CX, CARD_Y + LOOK_CARD_H + 2, n ? COLOR_OK : COLOR_DIM, s);
}

/* The list, until circle (0) or START with something marked (1: the list is still there, as it was left, for what
 * START asks to come back to it) */
static int mark_list(void)
{
    ui_scene(scene_marklist);
    drag_stop();
    for (;;) {
        u32 b = wait_nav(PAD_UP | PAD_DOWN | PAD_CROSS | PAD_CIRCLE | PAD_SQUARE | (ml.start ? PAD_START : 0));
        int i, on;
        if (!(b & (PAD_UP | PAD_DOWN)))
            drag_stop();
        if (b & PAD_CIRCLE) {
            sound_play(SND_BACK);
            return 0;
        }
        if (b & PAD_START) {
            sound_play(ml.count() ? SND_CONFIRM : SND_BACK);
            if (ml.count())
                return 1;
        } else if (b & PAD_CROSS) {
            on = !ml.on(ml.cursor);
            ml.set(ml.cursor, on);
            drag_start(on, ml.set);
            sound_play(on ? SND_CONFIRM : SND_BACK);
        } else if (b & PAD_SQUARE) {
            on = !ml_any();
            for (i = 0; i < ml.n; i++)
                ml.set(i, on);
            sound_play(on ? SND_CONFIRM : SND_BACK);
        } else {
            ui_lock();
            ml.cursor = list_move(b, ml.cursor, ml.n, LIST_ROWS);
            scroll_to(ml.cursor, &ml.top, LIST_ROWS);
            ui_unlock();
            sound_play(drag_moved(ml.cursor));   /* (X held: the row moved onto marked or unmarked as X did) */
        }
    }
}

/* the list's rows from 0, the cursor on the first */
static void ml_new(int n, int title, int start)
{
    ui_lock();
    ml.n = n;
    ml.cursor = ml.top = 0;
    ml.title = title;
    ml.start = start;
    ui_unlock();
}

/* -------- the games a template is for: the folders of game cards, each one marked or not */

static struct {
    const template_t *t;
    int first[MAX_CARDS];   /* the first card of each game's folder (indexes in cards[]) */
    int changed;            /* a game was marked or unmarked: templates.ini is written when the screen is left */
} gl;

static int games_on(int i) { return template_has_game(gl.t, cards[gl.first[i]].folder); }
static const card_t *games_card(int i) { return &cards[gl.first[i]]; }
static int games_count(void) { return template_games(gl.t); }   /* (the games it is for, those without cards too) */

static int games_set(int i, int on)
{
    const char *game = cards[gl.first[i]].folder;
    if (template_has_game(gl.t, game) == on)
        return 0;
    ui_lock();
    template_set_game(gl.t, game, on);
    gl.changed = 1;
    ui_unlock();
    return 1;
}

static const char *games_text(int i, char *buf)
{
    snprintf(buf, 64, "%s", game_of(&cards[gl.first[i]]));
    fit(FONT_TEXT, buf, 64, 236);   /* (up to where the big card's picture starts) */
    return buf;
}

static void template_games_screen(template_t *t)
{
    int i, k, n = 0;
    gl.t = t;
    gl.changed = 0;
    for (i = 0; i < nCards; i++) {
        if (cards[i].type != TYPE_GAMEID)
            continue;
        for (k = 0; k < n && strcasecmp(cards[gl.first[k]].folder, cards[i].folder); k++)
            ;
        if (k == n)
            gl.first[n++] = i;
    }
    if (!n) {
        message_wait(0, NULL, COLOR_WARN, T(T_TPL_NO_GAME_CARDS));
        return;
    }
    ml.text = games_text;
    ml.card = games_card;
    ml.on = games_on;
    ml.set = games_set;
    ml.count = games_count;
    ml_new(n, T_TPL_GAMES, 0);
    mark_list();
    if (!gl.changed)
        return;
    if (templates_save() != 0)
        message_wait(0, NULL, COLOR_ERROR, T(T_ERR_MC_WRITE));
    else if (template_games(t))   /* the cards of those games that lack it: offered now */
        template_to_cards(t, 1, 1, TYPE_GAMEID);
}

/* -------- the cards a template goes into, marked one by one */

static struct {
    int marked;
    int card[MAX_CARDS];            /* the cards: the game cards first, by their games' names (indexes in cards[]) */
    unsigned char on[MAX_CARDS];    /* marked */
} pk;

static int pick_on(int i) { return pk.on[i]; }
static const card_t *pick_card(int i) { return &cards[pk.card[i]]; }
static int pick_count(void) { return pk.marked; }

static int pick_set(int i, int on)
{
    if (pk.on[i] == on)
        return 0;
    ui_lock();
    pk.on[i] = on;
    pk.marked += on ? 1 : -1;
    ui_unlock();
    return 1;
}

static const char *pick_text(int i, char *buf)
{
    const card_t *c = &cards[pk.card[i]];
    char channel[12] = "";
    int k, same = 0;
    if (c->type != TYPE_GAMEID) {
        snprintf(buf, 64, "%s", c->base);
        return buf;
    }
    for (k = 0; k < ml.n; k++)
        same += !strcasecmp(cards[pk.card[k]].folder, c->folder);
    if (same > 1)   /* (a game with more than one card: which of them) */
        snprintf(channel, sizeof(channel), " (%d)", c->channel);
    snprintf(buf, 64 - sizeof(channel), "%s", game_of(c));
    fit(FONT_TEXT, buf, 64 - sizeof(channel), 236 - ui_measure(FONT_TEXT, channel));
    strcat(buf, channel);
    return buf;
}

/* "Select cards": the cards marked, START puts the template into them (replace = 0: only the saves each card lacks;
 * replace = 1: updates the saves of the template each card already has), asked first */
static void template_pick_cards(template_t *t, int replace)
{
    char s[300], f[100];
    int i, k, n = 0;
    if (!t->n) {
        message_wait(0, NULL, COLOR_WARN, T(T_TPL_EMPTY));
        return;
    }
    memset(&pk, 0, sizeof(pk));
    for (i = 0; i < nCards; i++) {   /* the game cards first: a template is mostly for them */
        if (cards[i].type != TYPE_GAMEID)
            continue;
        for (k = n++; k > 0 && strcasecmp(game_of(&cards[pk.card[k - 1]]), game_of(&cards[i])) > 0; k--)
            pk.card[k] = pk.card[k - 1];
        pk.card[k] = i;
    }
    for (i = 0; i < nCards; i++)
        if (cards[i].type != TYPE_GAMEID)
            pk.card[n++] = i;
    if (!n) {
        message_wait(0, NULL, COLOR_WARN, T(T_NO_CARDS_SD));
        return;
    }
    ml.text = pick_text;
    ml.card = pick_card;
    ml.on = pick_on;
    ml.set = pick_set;
    ml.count = pick_count;
    ml_new(n, T_TPL_PICK_CARDS, replace ? T_TPL_UPDATE_YES : T_TPL_APPLY);
    while (mark_list()) {   /* (circle on the question: back to the list, as it was) */
        snprintf(s, sizeof(s), T(replace ? T_TPL_UPDATE_PICK_ASK : T_TPL_PICK_ASK), t->name);
        if (replace) {
            if (!confirm(s, T(T_TPL_UPDATE_NOTE), T_TPL_UPDATE_YES))
                continue;
        } else {
            snprintf(f, sizeof(f), T(T_PICKED_N), pk.marked);
            if (!confirm(s, f, T_TPL_APPLY))
                continue;
        }
        for (i = k = 0; i < ml.n; i++)
            if (pk.on[i])
                gameCards[k++] = pk.card[i];
        find_active();
        cards_get(t, k, replace);
        return;
    }
}

/* "Update existing saves": on every game card, on every OPL VMC, or on the cards the user marks */
static void template_update_menu(template_t *t)
{
    enum { UP_GAMES, UP_VMCS, UP_PICK };
    const char *items[3];
    int id[3], n = 0, k = 0;
    if (!t->n) {
        message_wait(0, NULL, COLOR_WARN, T(T_TPL_EMPTY));
        return;
    }
    if (!standalone)
        items[n] = T(T_TPL_ALL_CARDS), id[n++] = UP_GAMES;
    if (has_kind(TYPE_VMC))
        items[n] = T(T_TPL_ALL_VMCS), id[n++] = UP_VMCS;
    items[n] = T(T_TPL_PICK_CARDS), id[n++] = UP_PICK;
    while ((k = choose(T(T_TPL_UPDATE), items, n, k < n ? k : 0)) >= 0) {
        if (id[k] == UP_GAMES)
            template_update_kind(t, TYPE_GAMEID);
        else if (id[k] == UP_VMCS)
            template_update_kind(t, TYPE_VMC);
        else
            template_pick_cards(t, 1);
    }
}

/* "Apply template...": to every game card, to every OPL VMC, to the cards the user marks, or only bringing up to date
 * the saves of the template the cards already have. Circle in any of them comes back here */
static void template_apply_menu(template_t *t)
{
    enum { AP_GAMES, AP_VMCS, AP_PICK, AP_UPDATE };
    const char *items[4];
    int id[4], n = 0, k = 0;
    if (!standalone)
        items[n] = T(T_TPL_ALL_CARDS), id[n++] = AP_GAMES;
    if (has_kind(TYPE_VMC))
        items[n] = T(T_TPL_ALL_VMCS), id[n++] = AP_VMCS;
    items[n] = T(T_TPL_PICK_CARDS), id[n++] = AP_PICK;
    items[n] = T(T_TPL_UPDATE), id[n++] = AP_UPDATE;
    while ((k = choose(T(T_TPL_APPLY_TITLE), items, n, k < n ? k : 0)) >= 0) {
        if (id[k] == AP_GAMES)
            template_to_cards(t, 0, 0, TYPE_GAMEID);
        else if (id[k] == AP_VMCS)
            template_to_cards(t, 0, 0, TYPE_VMC);
        else if (id[k] == AP_PICK)
            template_pick_cards(t, 0);
        else
            template_update_menu(t);
    }
}

/* -------- changing it: more saves, another name, or none of it */

static void template_add_saves(template_t *t)
{
    char s[300], f[100];
    int i, taken = 0, fresh, replace = 1, failed, n;
    if (!nCards) {
        message_wait(0, NULL, COLOR_WARN, T(T_NO_CARDS_SD));
        return;
    }
    if (!mark_saves())
        return;
    for (i = 0; i < marks.n; i++)
        taken += template_find_save(t, marks.save[i].s.folder) >= 0;
    fresh = marks.n - taken;
    if (taken) {   /* saves the template has: the marked ones take their place, or stay out */
        u32 b;
        snprintf(s, sizeof(s), T(T_TPL_REPLACE_ASK), taken);
        dlg_new(COLOR_TITLE, s);
        dlg_buttons(BUTTON_CIRCLE, T_BACK, BUTTON_CROSS, T_REPLACE);
        dlg_button(BUTTON_SQUARE, T_TPL_KEEP);
        dlg_show();
        b = wait_button(PAD_CROSS | PAD_CIRCLE | PAD_SQUARE, 0);
        if (!(b & (PAD_CROSS | PAD_SQUARE)) || (b & PAD_CIRCLE)) {
            sound_play(SND_BACK);
            return;
        }
        sound_play(SND_CONFIRM);
        replace = (b & PAD_CROSS) != 0;
    }
    if (t->n + fresh > TPL_SAVES) {
        snprintf(s, sizeof(s), T(T_TPL_FULL), TPL_SAVES);
        message_wait(0, NULL, COLOR_WARN, s);
        return;
    }
    if (!fresh && !replace)
        return;
    if (!taken) {
        snprintf(s, sizeof(s), T(T_TPL_ADD_ASK), t->name);
        snprintf(f, sizeof(f), T(T_MARKED_N), marks.n);
        if (!confirm(s, f, T_TPL_ADD))
            return;
    }
    n = marks_into(t, replace, &failed);
    snprintf(s, sizeof(s), T(T_TPL_ADDED), n);
    snprintf(f, sizeof(f), T(T_TPL_NOT_COPIED), failed);
    report(failed ? COLOR_WARN : COLOR_OK, s, NULL, failed ? f : NULL);
}

/* what triangle offers on a template (tplOpen): the one that is open, or the one the cursor is on in the list.
 * 0 = the template is gone, or isn't the one it was (renamed: tplOpen is the new one) */
static int template_options(void)
{
    enum { OPT_MAIN, OPT_ADD, OPT_APPLY, OPT_WARN, OPT_GAMES, OPT_RENAME, OPT_DELETE, OPTS };
    const char *items[OPTS];
    char name[TPL_NAME + 1], old[TPL_NAME + 1], s[300];
    template_t *t;
    int id[OPTS], n, k = 0;
    for (;;) {   /* circle in what comes next comes back here; circle here goes back to where triangle was pressed */
        int isMain = tplOpen == template_main();
        n = 0;
        items[n] = T(isMain ? T_TPL_UNMAKE_MAIN : T_TPL_MAKE_MAIN), id[n++] = OPT_MAIN;
        items[n] = T(T_TPL_ADD_SAVES), id[n++] = OPT_ADD;
        items[n] = T(T_TPL_APPLY_MENU), id[n++] = OPT_APPLY;
        if (settled_any(tplOpen))   /* ("Don't warn" was said of some of its cards, or they have its saves) */
            items[n] = T(T_TPL_WARN_AGAIN), id[n++] = OPT_WARN;
        if (!isMain && !standalone)   /* (the main one is every game's already; standalone has no game cards) */
            items[n] = T(T_TPL_GAMES), id[n++] = OPT_GAMES;
        items[n] = T(T_TPL_RENAME), id[n++] = OPT_RENAME;
        items[n] = T(T_TPL_DELETE), id[n++] = OPT_DELETE;
        if ((k = choose(tplOpen->name, items, n, k < n ? k : 0)) < 0)
            return 1;
        switch (id[k]) {
        case OPT_MAIN:
            template_toggle_main(tplOpen);
            break;
        case OPT_ADD:
            template_add_saves(tplOpen);
            return 1;   /* back to the template, where what it has now shows */
        case OPT_APPLY:
            template_apply_menu(tplOpen);
            break;
        case OPT_WARN:
            warn_again(tplOpen);
            if (!tplOpen)
                return 0;
            break;
        case OPT_GAMES:
            template_games_screen(tplOpen);
            break;
        case OPT_RENAME:
            snprintf(name, sizeof(name), "%s", tplOpen->name);
            snprintf(old, sizeof(old), "%s", tplOpen->name);
            if (!ask_name(name, tplOpen) || !strcmp(name, tplOpen->name))
                break;
            message(0, NULL, COLOR_TEXT, T(T_TPL_RENAMING));
            if ((t = template_rename(tplOpen, name)) != NULL) {
                tplOpen = t;
                return 1;
            }
            tplOpen = template_find(old);   /* (it may have moved in the list) */
            message_wait(0, NULL, COLOR_ERROR, T(T_TPL_RENAME_FAILED));
            if (!tplOpen)
                return 0;
            break;
        default:
            snprintf(s, sizeof(s), T(T_TPL_DELETE_ASK), tplOpen->name);
            if (!confirm(s, T(T_TPL_DELETE_NOTE), T_DELETE))
                break;
            if (template_delete(tplOpen) == 0) {
                tplOpen = NULL;
                return 0;
            }
            message_wait(0, NULL, COLOR_ERROR, T(T_TPL_DELETE_FAILED));
        }
    }
}

/* a template, open. name comes back as the name it has when the screen is left ("" = it was deleted) */
static void template_screen(char name[TPL_NAME + 1])
{
    if (!(tplOpen = template_find(name)))
        return;
    tpl_show(0);
    for (;;) {
        u32 b = browser_wait(PAD_CROSS | PAD_CIRCLE | PAD_TRIANGLE);
        if (b & PAD_CIRCLE) {
            sound_play(SND_BACK);
            break;
        }
        if ((b & PAD_CROSS) && brw.n) {
            int cursor = brw.cursor;
            sound_play(SND_CONFIRM);
            if (tpl_save_page(cursor))
                tpl_show(cursor);
            else
                browser_scene();
        } else if (b & PAD_TRIANGLE) {
            sound_play(SND_CONFIRM);
            if (!template_options())
                break;
            tpl_show(brw.cursor);
        }
    }
    browser_close();
    brwIcon = NULL;
    snprintf(name, TPL_NAME + 1, "%s", tplOpen ? tplOpen->name : "");
    tplOpen = NULL;
}

/* ------------------------------------------------------------ a new one */

/* asks its name, has its saves marked and copies them into it. name = the template made ("" = none was) */
static void template_create(char name[TPL_NAME + 1])
{
    char s[300], f[100], w[100];
    template_t *t;
    int i, n, failed;
    name[0] = 0;
    if (nTemplates >= TPL_MAX) {
        snprintf(s, sizeof(s), T(T_TPL_MANY), TPL_MAX);
        message_wait(0, NULL, COLOR_WARN, s);
        return;
    }
    if (!nCards) {
        message_wait(0, NULL, COLOR_WARN, T(T_NO_CARDS_SD));
        return;
    }
    for (i = 1; i < 100; i++) {   /* "Template 1", or the first number no template has */
        snprintf(name, TPL_NAME + 1, T(T_TPL_DEFAULT), i);
        if (!template_find(name))
            break;
    }
    if (!ask_name(name, NULL) || !mark_saves()) {
        name[0] = 0;
        return;
    }
    snprintf(s, sizeof(s), T(T_TPL_CREATE_ASK), name);
    snprintf(f, sizeof(f), T(T_MARKED_N), marks.n);
    if (!confirm(s, f, T_TPL_CREATE)) {
        name[0] = 0;
        return;
    }
    if (!(t = template_new(name))) {
        message_wait(0, NULL, COLOR_ERROR, T(T_TPL_FAILED));
        name[0] = 0;
        return;
    }
    n = marks_into(t, 1, &failed);
    log_msg("template %s made: %d save(s), %d not copied", name, n, failed);
    if (!n) {   /* a template of nothing is no template */
        template_delete(t);
        name[0] = 0;
        message_wait(0, NULL, COLOR_ERROR, T(T_TPL_FAILED));
        return;
    }
    snprintf(s, sizeof(s), T(T_TPL_CREATED), name);
    snprintf(f, sizeof(f), T(T_TPL_COPIED_N), n);
    snprintf(w, sizeof(w), T(T_TPL_NOT_COPIED), failed);
    report(COLOR_OK, s, f, failed ? w : NULL);
    /* the first template there is becomes the default one at once, as when it is made so in its options */
    if (nTemplates == 1 && !template_main() && (t = template_find(name)) != NULL)
        template_toggle_main(t);
}

/* ------------------------------------------------------------ the list of them */

static struct {
    int n, cursor, top;   /* the rows: "New template", the templates, and whether they are applied after a game */
} tl;

static const char *list_text(int i, char *buf)
{
    (void)buf;
    return !i ? T(T_TPL_NEW) : i == tl.n - 1 ? T(T_TPL_AFTER_GAME) : templates[i - 1].name;
}

static void scene_templates(float t)
{
    char s[64];
    const template_t *mainOne = template_main(), *shown;
    int row = mainOne ? (int)(mainOne - templates) + 1 - tl.top : -1, last = tl.n - 1 - tl.top;
    look_space();
    look_frame();
    ui_alpha(look_fade(t));
    rowsWide = 236;   /* (a template's name is longer than a card's: up to where the big card's picture starts) */
    list_rows(tl.n, tl.cursor, tl.top, list_text, NULL);
    rowsWide = 0;
    if (tl.top == 0) {   /* "New template": a plus before it, as "New card" has */
        float y = ROW_Y0 + ui_line_height(FONT_TEXT) / 2.0f + 1;
        ui_rect(LIST_X + 4, y - 1, 12, 2, COLOR_ACCENT, 0x70);
        ui_rect(LIST_X + 9, y - 6, 2, 12, COLOR_ACCENT, 0x70);
    }
    if (row >= 0 && row < LIST_ROWS) {   /* the main one: a yellow light before it */
        float y = ROW_Y0 + row * LIST_ROW_H + ui_line_height(FONT_TEXT) / 2.0f + 1;
        ui_image(IMG_GLOW, LIST_X + 1, y - 9, 18, 18, COLOR_TITLE, 0x80);
        ui_rect(LIST_X + 8, y - 2, 4, 4, COLOR_TITLE, 0x80);
    }
    if (last >= 0 && last < LIST_ROWS) {   /* after a game: a light that is green when it is on */
        float y = ROW_Y0 + last * LIST_ROW_H + ui_line_height(FONT_TEXT) / 2.0f + 1;
        u32 color = cfg.no_tpl_after_game ? 0x5A6478 : COLOR_OK;
        ui_image(IMG_GLOW, LIST_X + 1, y - 9, 18, 18, color, cfg.no_tpl_after_game ? 0x40 : 0x80);
        ui_rect(LIST_X + 8, y - 2, 4, 4, color, 0x80);
    }
    {   /* (a template has its options right here, without being opened, and square makes it the default one) */
        int on = tl.cursor > 0 && tl.cursor < tl.n - 1;
        legend_t l[4] = {{BUTTON_CIRCLE, T(T_BACK)}, {BUTTON_CROSS, T(tl.cursor == tl.n - 1 ? T_TPL_CHANGE : T_OPEN)},
                         {BUTTON_TRIANGLE, T(T_OPTIONS)}, {BUTTON_SQUARE, T(T_TPL_MAKE_MAIN)}};
        look_legend(l, !on ? 2 : &templates[tl.cursor - 1] == mainOne ? 3 : 4, 0);
    }
    look_title(CARD_CX, 82, T(T_TEMPLATES), 1);
    if (!tl.cursor) {
        look_card(CARD_X, CARD_Y, "+", NULL);
        return;
    }
    if (tl.cursor == tl.n - 1) {   /* what that is, where a template's picture would be: on or off, and which template
                                    * (in the yellow of its light in the list). All of it around the same middle */
        const char *name = mainOne ? mainOne->name : T(T_TPL_NO_MAIN);
        int max = LOOK_CARD_W + 32, font = ui_measure(FONT_TEXT, name) > max ? FONT_SMALL : FONT_TEXT, w = ui_measure(font, name);
        ui_text_center(FONT_TEXT, CARD_CX, CARD_Y + 30, cfg.no_tpl_after_game ? COLOR_DIM : COLOR_OK,
                       T(cfg.no_tpl_after_game ? T_TPL_OFF : T_TPL_ON));
        ui_text_fit(font, CARD_CX - (w > max ? max : w) / 2, CARD_Y + 62, max, mainOne ? COLOR_TITLE : COLOR_DIM, name);
        ui_paragraph_center(FONT_SMALL, CARD_CX, CARD_Y + 100, max, COLOR_DIM, T(T_TPL_AFTER_HINT));
        return;
    }
    shown = &templates[tl.cursor - 1];
    look_card(CARD_X, CARD_Y, NULL, shown->name);
    snprintf(s, sizeof(s), T(T_TPL_SUMMARY), shown->n, (int)((shown->bytes + 1023) / 1024));
    ui_text_center(FONT_TEXT, CARD_CX, CARD_Y + LOOK_CARD_H + 2, COLOR_DIM, s);
    if (shown == mainOne)
        ui_text_center(FONT_SMALL, CARD_CX, CARD_Y + LOOK_CARD_H + 24, COLOR_TITLE, T(T_TPL_MAIN));
}

/* the list is the templates there are now, with the cursor on the one of that name ("" = on "New template") */
static void list_set(const char *name)
{
    template_t *t = name[0] ? template_find(name) : NULL;
    ui_lock();
    tl.n = nTemplates + 2;
    tl.cursor = t ? (int)(t - templates) + 1 : 0;
    scroll_to(tl.cursor, &tl.top, LIST_ROWS);
    ui_unlock();
}

static void templates_screen(void)
{
    char name[TPL_NAME + 1] = "";
    message(0, NULL, COLOR_TEXT, T(T_LOADING));
    templates_scan();
    ui_lock();
    tl.top = 0;
    ui_unlock();
    list_set("");
    for (;;) {
        u32 b;
        ui_scene(scene_templates);
        b = wait_nav(PAD_UP | PAD_DOWN | PAD_CROSS | PAD_CIRCLE | PAD_TRIANGLE | PAD_SQUARE);
        if (b & PAD_CIRCLE) {
            sound_play(SND_BACK);
            return;
        }
        if (b & PAD_SQUARE) {   /* the template the cursor is on becomes the default one (the default one stays it) */
            if (tl.cursor == 0 || tl.cursor == tl.n - 1 || &templates[tl.cursor - 1] == template_main())
                continue;
            sound_play(SND_CONFIRM);
            snprintf(name, sizeof(name), "%s", templates[tl.cursor - 1].name);
            template_toggle_main(&templates[tl.cursor - 1]);
            list_set(name);
            continue;
        }
        if (b & (PAD_UP | PAD_DOWN)) {
            ui_lock();
            tl.cursor = list_move(b, tl.cursor, tl.n, LIST_ROWS);
            scroll_to(tl.cursor, &tl.top, LIST_ROWS);
            ui_unlock();
            sound_play(SND_MOVE);
            continue;
        }
        if (b & PAD_TRIANGLE) {   /* the options of the template the cursor is on */
            if (tl.cursor == 0 || tl.cursor == tl.n - 1)
                continue;
            sound_play(SND_CONFIRM);
            tplOpen = &templates[tl.cursor - 1];
            template_options();
            snprintf(name, sizeof(name), "%s", tplOpen ? tplOpen->name : "");
            tplOpen = NULL;
            browser_close();   /* (saves may have been marked on the cards) */
            list_set(name);
            continue;
        }
        sound_play(SND_CONFIRM);
        if (tl.cursor == tl.n - 1) {   /* after a game: on, or off */
            ui_lock();
            cfg.no_tpl_after_game = !cfg.no_tpl_after_game;
            ui_unlock();
            config_set("templates", "after_game", cfg.no_tpl_after_game ? "no" : "yes");
            continue;
        }
        if (!tl.cursor) {
            template_create(name);
            if (!name[0]) {
                list_set("");
                continue;
            }
        } else
            snprintf(name, sizeof(name), "%s", templates[tl.cursor - 1].name);
        list_set(name);   /* (a new one is in the list from now on, whatever comes next) */
        template_screen(name);
        list_set(name);
    }
}

/* ------------------------------------------------------------ the tools */

void tools_screen(void)
{
    const char *items[2];
    int k = 0, n, own = standalone && appOnCard;   /* (the data on a memory card: no room for templates there) */
    for (;;) {
        n = 0;
        if (!own)
            items[n++] = T(T_TEMPLATES);
        items[n++] = T(T_SAFETY_TITLE);
        if ((k = choose(T(T_TOOLS), items, n, k < n ? k : 0)) < 0)
            return;
        if (k == 0 && !own)
            templates_screen();
        else
            safety_screen();
    }
}
