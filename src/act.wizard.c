/**************************************************************************
 *  File: act.wizard.c                                      Part of tbaMUD *
 *  Usage: Player-level god commands and other goodies.                    *
 *                                                                         *
 *  All rights reserved.  See license for complete information.            *
 *                                                                         *
 *  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
 *  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
 **************************************************************************/

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "interpreter.h"
#include "handler.h"
#include "db.h"
#include "spells.h"
#include "house.h"
#include "screen.h"
#include "constants.h"
#include "oasis.h"
#include "dg_scripts.h"
#include "shop.h"
#include "act.h"
#include "genzon.h" /* for real_zone_by_thing */
#include "class.h"
#include "genolc.h"
#include "genobj.h"
#include "fight.h"
#include "house.h"
#include "modify.h"
#include "quest.h"
#include "ban.h"
#include "screen.h"
#include "spedit.h"
#include "spirits.h"
#include "graph.h"
#include "emotion_projection.h"
#include "sec.h"
#include "shadow_timeline.h"
#include <math.h>

/* external functions*/
extern char *get_spell_name(int vnum);
extern void raise_online(struct char_data *ch, struct char_data *raiser, struct obj_data *corpse, room_rnum targ_room,
                         int restore);
/* local utility functions with file scope */
static int perform_set(struct char_data *ch, struct char_data *vict, int mode, char *val_arg);
static void perform_immort_invis(struct char_data *ch, int level);
static void list_zone_commands_room(struct char_data *ch, room_vnum rvnum);
static void do_stat_room(struct char_data *ch, struct room_data *rm);
static void do_stat_object(struct char_data *ch, struct obj_data *j);
static void do_stat_character(struct char_data *ch, struct char_data *k);
/* Growable text buffer for long staff listings that are sent with page_string(). */
struct stat_outbuf {
    char *buf;
    size_t len;
    size_t cap;
};

static void stat_outbuf_printf(struct stat_outbuf *o, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void stat_outbuf_printf(struct stat_outbuf *o, const char *fmt, ...)
{
    va_list args;
    int need;

    va_start(args, fmt);
    need = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (need < 0)
        return;

    if (o->len + (size_t)need + 1 > o->cap) {
        size_t ncap = o->cap ? o->cap : 4096;
        while (o->len + (size_t)need + 1 > ncap)
            ncap *= 2;
        char *nbuf = realloc(o->buf, ncap);
        if (!nbuf)
            return;
        o->buf = nbuf;
        o->cap = ncap;
    }

    va_start(args, fmt);
    vsnprintf(o->buf + o->len, o->cap - o->len, fmt, args);
    va_end(args);
    o->len += (size_t)need;
}

static void do_stat_malp(struct char_data *ch, struct char_data *mob);
static void do_stat_shadow(struct char_data *ch, struct char_data *mob);
static void stop_snooping(struct char_data *ch);
static size_t print_zone_to_buf(char *bufptr, size_t left, zone_rnum zone, int listall);
static struct char_data *is_in_game(long idnum);
static void mob_checkload(struct char_data *ch, mob_vnum mvnum);
static void obj_checkload(struct char_data *ch, obj_vnum ovnum);
static void trg_checkload(struct char_data *ch, trig_vnum tvnum);
static void mod_llog_entry(struct last_entry *llast, int type);
static int get_max_recent(void);
static void clear_recent(struct recent_player *this);
static struct recent_player *create_recent(void);
const char *get_spec_func_name(SPECIAL(*func));
bool zedit_get_levels(struct descriptor_data *d, char *buf);

/* Shared interaction-type names for INTERACT_* constants (structs.h).
 * Kept in one place to stay in sync with INTERACT_ATTACKED … INTERACT_SOCIAL_NEUTRAL. */
static const char *const interact_type_names[] = {
    "Attacked",       "Healed",       "ReceivedItem",  "StolenFrom",     "Rescued",       "Assisted",     "Social+",
    "Social-",        "SocialViol",   "AllyDied",      "WitnessedDeath", "QuestComplete", "QuestFail",    "Betrayal",
    "OffensiveMagic", "SupportMagic", "AbandonedAlly", "Sacrifice",      "Deceive",       "SocialNeutral"};

/* Local Globals */
static struct recent_player *recent_list = NULL; /** Global list of recent players */

static int purge_room(room_rnum room)
{
    int j;
    struct char_data *vict;

    if (room == NOWHERE || room > top_of_world)
        return 0;

    for (vict = world[room].people; vict; vict = vict->next_in_room) {
        if (!IS_NPC(vict))
            continue;

        /* Dump inventory. */
        while (vict->carrying)
            extract_obj(vict->carrying);

        /* Dump equipment. */
        for (j = 0; j < NUM_WEARS; j++)
            if (GET_EQ(vict, j))
                extract_obj(GET_EQ(vict, j));

        /* Dump character. */
        extract_char(vict);
    }

    /* Clear the ground. */
    while (world[room].contents)
        extract_obj(world[room].contents);

    return 1;
}

ACMD(do_wizhelp)
{
    extern int *cmd_sort_info;
    int no = 1, i, cmd_num;
    int level;

    if (!ch->desc)
        return;

    send_to_char(ch, "Os seguintes comandos privilegiados estão disponíveis:\r\n");

    for (level = LVL_IMPL; level >= LVL_IMMORT; level--) {
        send_to_char(ch, "%sNível %d%s:\r\n", CCCYN(ch, C_NRM), level, CCNRM(ch, C_NRM));
        for (no = 1, cmd_num = 1; complete_cmd_info[cmd_sort_info[cmd_num]].command[0] != '\n'; cmd_num++) {
            i = cmd_sort_info[cmd_num];

            if (complete_cmd_info[i].minimum_level != level)
                continue;

            send_to_char(ch, "%-14s%s", complete_cmd_info[i].command, no++ % 7 == 0 ? "\r\n" : "");
        }
        if (no % 7 != 1)
            send_to_char(ch, "\r\n");
        if (level != LVL_IMMORT)
            send_to_char(ch, "\r\n");
    }
}

ACMD(do_echo)
{
    skip_spaces(&argument);

    if (!*argument)
        send_to_char(ch, "Sim.. mas o quê?\r\n");
    else {
        char buf[MAX_INPUT_LENGTH + 4];

        if (subcmd == SCMD_EMOTE)
            snprintf(buf, sizeof(buf), "$n %s", argument);
        else {
            strlcpy(buf, argument, sizeof(buf));
            mudlog(CMP, MAX(LVL_BUILDER, GET_INVIS_LEV(ch)), TRUE, "(GC) %s echoed: %s", GET_NAME(ch), buf);
        }
        act(buf, FALSE, ch, 0, 0, TO_ROOM);

        if (!IS_NPC(ch) && PRF_FLAGGED(ch, PRF_NOREPEAT))
            send_to_char(ch, "%s", CONFIG_OK);
        else
            act(buf, FALSE, ch, 0, 0, TO_CHAR);
    }
}

ACMD(do_send)
{
    char arg[MAX_INPUT_LENGTH], buf[MAX_INPUT_LENGTH];
    struct char_data *vict;

    half_chop(argument, arg, buf);

    if (!*arg) {
        send_to_char(ch, "Enviar o quê para quem?\r\n");
        return;
    }
    if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD))) {
        send_to_char(ch, "%s", CONFIG_NOPERSON);
        return;
    }
    send_to_char(vict, "%s\r\n", buf);
    mudlog(CMP, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s sent %s: %s", GET_NAME(ch), GET_NAME(vict), buf);

    if (!IS_NPC(ch) && PRF_FLAGGED(ch, PRF_NOREPEAT))
        send_to_char(ch, "Enviado.\r\n");
    else
        send_to_char(ch, "Você enviou '%s' para %s.\r\n", buf, GET_NAME(vict));
}

/* take a string, and return an rnum.. used for goto, at, etc.  -je 4/6/93 */
room_rnum find_target_room(struct char_data *ch, char *rawroomstr)
{
    room_rnum location = NOWHERE;
    char roomstr[MAX_INPUT_LENGTH];

    one_argument(rawroomstr, roomstr);

    if (!*roomstr) {
        send_to_char(ch, "Você deve fornecer um número ou nome de sala.\r\n");
        return (NOWHERE);
    }

    if (isdigit(*roomstr) && !strchr(roomstr, '.')) {
        if ((location = real_room((room_vnum)atoi(roomstr))) == NOWHERE) {
            send_to_char(ch, "Não existe sala com esse número.\r\n");
            return (NOWHERE);
        }
    } else {
        struct char_data *target_mob;
        struct obj_data *target_obj;
        char *mobobjstr = roomstr;
        int num;

        num = get_number(&mobobjstr);
        if ((target_mob = get_char_vis(ch, mobobjstr, &num, FIND_CHAR_WORLD)) != NULL) {
            if ((location = IN_ROOM(target_mob)) == NOWHERE) {
                send_to_char(ch, "Esse personagem está atualmente perdido.\r\n");
                return (NOWHERE);
            }
        } else if ((target_obj = get_obj_vis(ch, mobobjstr, &num)) != NULL) {
            if (IN_ROOM(target_obj) != NOWHERE)
                location = IN_ROOM(target_obj);
            else if (target_obj->carried_by && IN_ROOM(target_obj->carried_by) != NOWHERE)
                location = IN_ROOM(target_obj->carried_by);
            else if (target_obj->worn_by && IN_ROOM(target_obj->worn_by) != NOWHERE)
                location = IN_ROOM(target_obj->worn_by);

            if (location == NOWHERE) {
                send_to_char(ch, "Esse objeto atualmente não está em uma sala.\r\n");
                return (NOWHERE);
            }
        }

        if (location == NOWHERE) {
            send_to_char(ch, "Nada existe com esse nome.\r\n");
            return (NOWHERE);
        }
    }

    /* A location has been found -- if you're >= GRGOD, no restrictions. */
    if (GET_LEVEL(ch) >= LVL_GRGOD)
        return (location);

    if (ROOM_FLAGGED(location, ROOM_GODROOM))
        send_to_char(ch, "Você não é divino o suficiente para usar essa sala!\r\n");
    else if (ROOM_FLAGGED(location, ROOM_PRIVATE) && world[location].people && world[location].people->next_in_room)
        send_to_char(ch, "Há uma conversa privada acontecendo nessa sala.\r\n");
    else if (ROOM_FLAGGED(location, ROOM_HOUSE) && !House_can_enter(ch, GET_ROOM_VNUM(location)))
        send_to_char(ch, "Essa é propriedade privada -- proibido invadir!\r\n");
    else
        return (location);
    return (NOWHERE);
}

ACMD(do_at)
{
    char command[MAX_INPUT_LENGTH], buf[MAX_INPUT_LENGTH];
    room_rnum location, original_loc;

    half_chop(argument, buf, command);
    if (!*buf) {
        send_to_char(ch, "Você deve fornecer um número ou nome de sala.\r\n");
        return;
    }

    if (!*command) {
        send_to_char(ch, "O que você quer fazer lá?\r\n");
        return;
    }

    if ((location = find_target_room(ch, buf)) == NOWHERE)
        return;

    /* a location has been found. */
    original_loc = IN_ROOM(ch);
    char_from_room(ch);
    char_to_room(ch, location);
    command_interpreter(ch, command);

    /* check if the char is still there */
    if (IN_ROOM(ch) == location) {
        char_from_room(ch);
        char_to_room(ch, original_loc);
    }
}

ACMD(do_goto)
{
    char buf[MAX_STRING_LENGTH];
    room_rnum location;

    if ((location = find_target_room(ch, argument)) == NOWHERE)
        return;

    if (ZONE_FLAGGED(GET_ROOM_ZONE(location), ZONE_NOIMMORT) && (GET_LEVEL(ch) >= LVL_IMMORT) &&
        (GET_LEVEL(ch) < LVL_GRGOD)) {
        send_to_char(ch, "Desculpe, essa zona é proibida para imortais!");
        return;
    }

    snprintf(buf, sizeof(buf), "$n %s", POOFOUT(ch) ? POOFOUT(ch) : "disappears in a puff of smoke.");
    act(buf, TRUE, ch, 0, 0, TO_ROOM);

    char_from_room(ch);
    char_to_room(ch, location);

    snprintf(buf, sizeof(buf), "$n %s", POOFIN(ch) ? POOFIN(ch) : "appears with an ear-splitting bang.");
    act(buf, TRUE, ch, 0, 0, TO_ROOM);

    look_at_room(ch, 0);
    enter_wtrigger(&world[IN_ROOM(ch)], ch, -1);
}

ACMD(do_trans)
{
    char buf[MAX_INPUT_LENGTH];
    struct descriptor_data *i;
    struct char_data *victim;

    one_argument(argument, buf);
    if (!*buf)
        send_to_char(ch, "Quem você deseja transferir?\r\n");
    else if (str_cmp("all", buf)) {
        if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_WORLD)))
            send_to_char(ch, "%s", CONFIG_NOPERSON);
        else if (victim == ch)
            send_to_char(ch, "Isso não faz muito sentido, não é?\r\n");
        else {
            if ((GET_LEVEL(ch) < GET_LEVEL(victim)) && !IS_NPC(victim)) {
                send_to_char(ch, "Vá transferir alguém do seu tamanho.\r\n");
                return;
            }
            act("$n desaparece numa nuvem de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
            char_from_room(victim);
            char_to_room(victim, IN_ROOM(ch));
            act("$n surge numa baforada de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
            act("$n transferiu você!", FALSE, ch, 0, victim, TO_VICT);
            look_at_room(victim, 0);

            enter_wtrigger(&world[IN_ROOM(victim)], victim, -1);
        }
    } else { /* Trans All */
        if (GET_LEVEL(ch) < LVL_GRGOD) {
            send_to_char(ch, "Acho que não.\r\n");
            return;
        }

        for (i = descriptor_list; i; i = i->next)
            if (STATE(i) == CON_PLAYING && i->character && i->character != ch) {
                victim = i->character;
                if (GET_LEVEL(victim) >= GET_LEVEL(ch))
                    continue;
                act("$n desaparece numa nuvem de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
                char_from_room(victim);
                char_to_room(victim, IN_ROOM(ch));
                act("$n surge numa baforada de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
                act("$n transferiu você!", FALSE, ch, 0, victim, TO_VICT);
                look_at_room(victim, 0);
                enter_wtrigger(&world[IN_ROOM(victim)], victim, -1);
            }
        send_to_char(ch, "%s", CONFIG_OK);
    }
}

ACMD(do_teleport)
{
    char buf[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];
    struct char_data *victim;
    room_rnum target;

    two_arguments(argument, buf, buf2);

    if (!*buf)
        send_to_char(ch, "Quem você deseja teletransportar?\r\n");
    else if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_WORLD)))
        send_to_char(ch, "%s", CONFIG_NOPERSON);
    else if (victim == ch)
        send_to_char(ch, "Use 'goto' para se teletransportar.\r\n");
    else if (GET_LEVEL(victim) >= GET_LEVEL(ch))
        send_to_char(ch, "Talvez você não devesse fazer isso.\r\n");
    else if (!*buf2)
        send_to_char(ch, "Para onde você deseja enviar essa pessoa?\r\n");
    else if ((target = find_target_room(ch, buf2)) != NOWHERE) {
        send_to_char(ch, "%s", CONFIG_OK);
        act("$n desaparece numa baforada de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
        char_from_room(victim);
        char_to_room(victim, target);
        act("$n surge numa baforada de fumaça.", FALSE, victim, 0, 0, TO_ROOM);
        act("$n teletransportou você!", FALSE, ch, 0, (char *)victim, TO_VICT);
        look_at_room(victim, 0);
        enter_wtrigger(&world[IN_ROOM(victim)], victim, -1);
    }
}

ACMD(do_vnum)
{
    char buf[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];
    int good_arg = 0;

    half_chop(argument, buf, buf2);

    if (!*buf || !*buf2) {
        send_to_char(ch, "Uso: vnum { obj | mob | room | trig } <nome>\r\n");
        return;
    }
    if (is_abbrev(buf, "mob") && (good_arg = 1))
        if (!vnum_mobile(buf2, ch))
            send_to_char(ch, "Nenhum mobile com esse nome.\r\n");

    if (is_abbrev(buf, "obj") && (good_arg = 1))
        if (!vnum_object(buf2, ch))
            send_to_char(ch, "Nenhum objeto com esse nome.\r\n");

    if (is_abbrev(buf, "room") && (good_arg = 1))
        if (!vnum_room(buf2, ch))
            send_to_char(ch, "Nenhuma sala com esse nome.\r\n");

    if (is_abbrev(buf, "trig") && (good_arg = 1))
        if (!vnum_trig(buf2, ch))
            send_to_char(ch, "Nenhum trigger com esse nome.\r\n");

    if (!good_arg)
        send_to_char(ch, "Uso: vnum { obj | mob | room | trig } <nome>\r\n");
}

#define ZOCMD zone_table[zrnum].cmd[subcmd]

static void list_zone_commands_room(struct char_data *ch, room_vnum rvnum)
{
    zone_rnum zrnum = real_zone_by_thing(rvnum);
    room_rnum rrnum = real_room(rvnum), cmd_room = NOWHERE;
    int subcmd = 0, count = 0;

    if (zrnum == NOWHERE || rrnum == NOWHERE) {
        send_to_char(ch, "Nenhuma informação de zona disponível.\r\n");
        return;
    }

    get_char_colors(ch);

    send_to_char(ch, "Comandos de zona nessa sala:%s\r\n", yel);
    while (ZOCMD.command != 'S') {
        switch (ZOCMD.command) {
            case 'M':
            case 'O':
            case 'T':
            case 'V':
                cmd_room = ZOCMD.arg3;
                break;
            case 'D':
            case 'R':
            case 'C':
                cmd_room = ZOCMD.arg1;
                break;
            default:
                break;
        }
        if (cmd_room == rrnum) {
            count++;
            /* start listing */
            switch (ZOCMD.command) {
                case 'M':
                    send_to_char(ch, "%sCarregar %s [%s%d%s], Max : %d\r\n", ZOCMD.if_flag ? " então " : "",
                                 mob_proto[ZOCMD.arg1].player.short_descr, cyn, mob_index[ZOCMD.arg1].vnum, yel,
                                 ZOCMD.arg2);
                    break;
                case 'G':
                    send_to_char(ch, "%sDar %s [%s%d%s], Max : %d\r\n", ZOCMD.if_flag ? " então " : "",
                                 obj_proto[ZOCMD.arg1].short_description, cyn, obj_index[ZOCMD.arg1].vnum, yel,
                                 ZOCMD.arg2);
                    break;
                case 'O':
                    send_to_char(ch, "%sCarregar %s [%s%d%s], Max : %d\r\n", ZOCMD.if_flag ? " então " : "",
                                 obj_proto[ZOCMD.arg1].short_description, cyn, obj_index[ZOCMD.arg1].vnum, yel,
                                 ZOCMD.arg2);
                    break;
                case 'E':
                    send_to_char(ch, "%sEquipar com %s [%s%d%s], %s, Max : %d\r\n", ZOCMD.if_flag ? " então " : "",
                                 obj_proto[ZOCMD.arg1].short_description, cyn, obj_index[ZOCMD.arg1].vnum, yel,
                                 equipment_types[ZOCMD.arg3], ZOCMD.arg2);
                    break;
                case 'P':
                    send_to_char(ch, "%sColocar %s [%s%d%s] em %s [%s%d%s], Max : %d\r\n",
                                 ZOCMD.if_flag ? " então " : "", obj_proto[ZOCMD.arg1].short_description, cyn,
                                 obj_index[ZOCMD.arg1].vnum, yel, obj_proto[ZOCMD.arg3].short_description, cyn,
                                 obj_index[ZOCMD.arg3].vnum, yel, ZOCMD.arg2);
                    break;
                case 'R':
                    send_to_char(ch, "%sRemover %s [%s%d%s] da sala.\r\n", ZOCMD.if_flag ? " então " : "",
                                 obj_proto[ZOCMD.arg2].short_description, cyn, obj_index[ZOCMD.arg2].vnum, yel);
                    break;
                case 'D':
                    send_to_char(ch, "%sDefinir porta %s como %s.\r\n", ZOCMD.if_flag ? " então " : "",
                                 dirs[ZOCMD.arg2],
                                 ZOCMD.arg3 ? ((ZOCMD.arg3 == 1) ? "fechada" : "trancada") : "aberta");
                    break;
                case 'T':
                    send_to_char(
                        ch, "%sAnexar trigger %s%s%s [%s%d%s] ao %s\r\n", ZOCMD.if_flag ? " então " : "", cyn,
                        trig_index[ZOCMD.arg2]->proto->name, yel, cyn, trig_index[ZOCMD.arg2]->vnum, yel,
                        ((ZOCMD.arg1 == MOB_TRIGGER)
                             ? "mobile"
                             : ((ZOCMD.arg1 == OBJ_TRIGGER) ? "object"
                                                            : ((ZOCMD.arg1 == WLD_TRIGGER) ? "room" : "????"))));
                    break;
                case 'V':
                    send_to_char(
                        ch, "%sAtribuir global %s:%d ao %s = %s\r\n", ZOCMD.if_flag ? " então " : "", ZOCMD.sarg1,
                        ZOCMD.arg2,
                        ((ZOCMD.arg1 == MOB_TRIGGER)
                             ? "mobile"
                             : ((ZOCMD.arg1 == OBJ_TRIGGER) ? "objeto"
                                                            : ((ZOCMD.arg1 == WLD_TRIGGER) ? "sala" : "????"))),
                        ZOCMD.sarg2);
                    break;
                case 'C':
                    send_to_char(ch, "%sVerificar %s [%s%d%s], Max : %d\r\n", ZOCMD.if_flag ? " então " : "",
                                 mob_proto[ZOCMD.arg2].player.short_descr, cyn, mob_index[ZOCMD.arg2].vnum, yel,
                                 ZOCMD.arg1);
                    break;
                default:
                    send_to_char(ch, "<Comando Desconhecido>\r\n");
                    break;
            }
        }
        subcmd++;
    }
    send_to_char(ch, "%s", nrm);
    if (!count)
        send_to_char(ch, "Nenhum!\r\n");
}

#undef ZOCMD

static void do_stat_room(struct char_data *ch, struct room_data *rm)
{
    char buf2[MAX_STRING_LENGTH];
    struct extra_descr_data *desc;
    int i, found, column;
    struct obj_data *j;
    struct char_data *k;

    send_to_char(ch, "Nome da sala: %s%s%s\r\n", CCCYN(ch, C_NRM), rm->name, CCNRM(ch, C_NRM));

    sprinttype(rm->sector_type, sector_types, buf2, sizeof(buf2));
    send_to_char(ch, "Zona: [%3d], VNum: [%s%5d%s], RNum: [%5d], IDNum: [%5ld], Tipo: %s\r\n",
                 zone_table[rm->zone].number, CCGRN(ch, C_NRM), rm->number, CCNRM(ch, C_NRM), real_room(rm->number),
                 room_script_id(rm), buf2);

    sprintbitarray(rm->room_flags, room_bits, RF_ARRAY_MAX, buf2);
    send_to_char(ch, "SpecProc: %s, Flags: %s\r\n", rm->func == NULL ? "Nenhum" : get_spec_func_name(rm->func), buf2);

    send_to_char(ch, "Descrição:\r\n%s", rm->description ? rm->description : "  Nenhuma.\r\n");

    if (rm->ex_description) {
        send_to_char(ch, "Descrições extras:%s", CCCYN(ch, C_NRM));
        for (desc = rm->ex_description; desc; desc = desc->next)
            send_to_char(ch, " [%s]", desc->keyword);
        send_to_char(ch, "%s\r\n", CCNRM(ch, C_NRM));
    }

    send_to_char(ch, "Personagens presentes:%s", CCYEL(ch, C_NRM));
    column = 14; /* ^^^ strlen ^^^ */
    for (found = FALSE, k = rm->people; k; k = k->next_in_room) {
        if (!CAN_SEE(ch, k))
            continue;

        column += send_to_char(ch, "%s %s(%s)", found++ ? "," : "", GET_NAME(k),
                               !IS_NPC(k) ? "PC" : (!IS_MOB(k) ? "NPC" : "MOB"));
        if (column >= 62) {
            send_to_char(ch, "%s\r\n", k->next_in_room ? "," : "");
            found = FALSE;
            column = 0;
        }
    }
    send_to_char(ch, "%s", CCNRM(ch, C_NRM));

    if (rm->contents) {
        send_to_char(ch, "Conteúdo:%s", CCGRN(ch, C_NRM));
        column = 9; /* ^^^ strlen ^^^ */

        for (found = 0, j = rm->contents; j; j = j->next_content) {
            if (!CAN_SEE_OBJ(ch, j))
                continue;

            column += send_to_char(ch, "%s %s", found++ ? "," : "", j->short_description);
            if (column >= 62) {
                send_to_char(ch, "%s\r\n", j->next_content ? "," : "");
                found = FALSE;
                column = 0;
            }
        }
        send_to_char(ch, "%s", CCNRM(ch, C_NRM));
    }

    for (i = 0; i < DIR_COUNT; i++) {
        char buf1[128];

        if (!rm->dir_option[i])
            continue;

        if (rm->dir_option[i]->to_room == NOWHERE)
            snprintf(buf1, sizeof(buf1), " %sNONE%s", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
        else
            snprintf(buf1, sizeof(buf1), "%s%5d%s", CCCYN(ch, C_NRM), GET_ROOM_VNUM(rm->dir_option[i]->to_room),
                     CCNRM(ch, C_NRM));

        sprintbit(rm->dir_option[i]->exit_info, exit_bits, buf2, sizeof(buf2));

        send_to_char(ch, "Saída %s%-5s%s:  Para: [%s], Chave: [%5d], Palavras: %s, Tipo: %s\r\n%s", CCCYN(ch, C_NRM),
                     dirs[i], CCNRM(ch, C_NRM), buf1, rm->dir_option[i]->key == NOTHING ? -1 : rm->dir_option[i]->key,
                     rm->dir_option[i]->keyword ? rm->dir_option[i]->keyword : "Nenhuma", buf2,
                     rm->dir_option[i]->general_description ? rm->dir_option[i]->general_description
                                                            : "  Nenhuma descrição de saída.\r\n");
    }

    /* check the room for a script */
    do_sstat_room(ch, rm);

    list_zone_commands_room(ch, rm->number);
}

static void do_stat_object(struct char_data *ch, struct obj_data *j)
{
    int i, found;
    obj_vnum vnum;
    struct obj_data *j2;
    struct extra_descr_data *desc;
    char buf[MAX_STRING_LENGTH];
    struct char_data *tempch;

    send_to_char(ch, "Nome: '%s%s%s', Palavras: %s\r\n", CCYEL(ch, C_NRM),
                 j->short_description ? j->short_description : "<Nenhum>", CCNRM(ch, C_NRM), j->name);

    vnum = GET_OBJ_VNUM(j);
    sprinttype(GET_OBJ_TYPE(j), item_types, buf, sizeof(buf));
    send_to_char(ch, "VNum: [%s%5d%s], RNum: [%5d], Idnum: [%5ld], Tipo: %s, SpecProc: %s\r\n", CCGRN(ch, C_NRM), vnum,
                 CCNRM(ch, C_NRM), GET_OBJ_RNUM(j), obj_script_id(j), buf,
                 GET_OBJ_SPEC(j) ? (get_spec_func_name(GET_OBJ_SPEC(j))) : "Nenhum");

    send_to_char(ch, "L-Desc: '%s%s%s'\r\n", CCYEL(ch, C_NRM), j->description ? j->description : "<Nenhuma>",
                 CCNRM(ch, C_NRM));

    send_to_char(ch, "A-Desc: '%s%s%s'\r\n", CCYEL(ch, C_NRM),
                 j->action_description ? j->action_description : "<Nenhuma>", CCNRM(ch, C_NRM));

    if (j->ex_description) {
        send_to_char(ch, "Descrições extras:%s", CCCYN(ch, C_NRM));
        for (desc = j->ex_description; desc; desc = desc->next)
            send_to_char(ch, " [%s]", desc->keyword);
        send_to_char(ch, "%s\r\n", CCNRM(ch, C_NRM));
    }

    sprintbitarray(GET_OBJ_WEAR(j), wear_bits, TW_ARRAY_MAX, buf);
    send_to_char(ch, "Pode ser usado em: %s\r\n", buf);

    sprintbitarray(GET_OBJ_AFFECT(j), affected_bits, AF_ARRAY_MAX, buf);
    send_to_char(ch, "Bits de personagem: %s\r\n", buf);

    sprintbitarray(GET_OBJ_EXTRA(j), extra_bits, EF_ARRAY_MAX, buf);
    send_to_char(ch, "Flags extras   : %s\r\n", buf);

    send_to_char(ch, "Peso: %d, Valor: %d, Custo/dia: %d, Timer: %d, Nível mín: %d\r\n", GET_OBJ_WEIGHT(j),
                 GET_OBJ_COST(j), GET_OBJ_RENT(j), GET_OBJ_TIMER(j), GET_OBJ_LEVEL(j));

    send_to_char(ch, "Na sala: %d (%s), ", GET_ROOM_VNUM(IN_ROOM(j)),
                 IN_ROOM(j) == NOWHERE ? "Lugar nenhum" : world[IN_ROOM(j)].name);

    /* In order to make it this far, we must already be able to see the
       character holding the object. Therefore, we do not need CAN_SEE(). */
    send_to_char(ch, "No objeto: %s, ", j->in_obj ? j->in_obj->short_description : "Nenhum");
    send_to_char(ch, "Carregado por: %s, ", j->carried_by ? GET_NAME(j->carried_by) : "Ninguém");
    send_to_char(ch, "Usado por: %s\r\n", j->worn_by ? GET_NAME(j->worn_by) : "Ninguém");

    switch (GET_OBJ_TYPE(j)) {
        case ITEM_LIGHT:
            if (GET_OBJ_VAL(j, 2) == -1)
                send_to_char(ch, "Horas restantes: Infinitas\r\n");
            else
                send_to_char(ch, "Horas restantes: [%d]\r\n", GET_OBJ_VAL(j, 2));
            break;
        case ITEM_SCROLL:
        case ITEM_POTION:
            send_to_char(ch, "Magias: (Nível %d) %s, %s, %s\r\n", GET_OBJ_VAL(j, 0), get_spell_name(GET_OBJ_VAL(j, 1)),
                         get_spell_name(GET_OBJ_VAL(j, 2)), get_spell_name(GET_OBJ_VAL(j, 3)));
            break;
        case ITEM_WAND:
        case ITEM_STAFF:
            send_to_char(ch, "Magia: %s no nível %d, %d (de %d) cargas restantes\r\n",
                         get_spell_name(GET_OBJ_VAL(j, 3)), GET_OBJ_VAL(j, 0), GET_OBJ_VAL(j, 2), GET_OBJ_VAL(j, 1));
            break;
        case ITEM_WEAPON:
            send_to_char(ch, "Dano: %dd%d, Dano Médio: %.1f. Tipo de mensagem: %s\r\n", GET_OBJ_VAL(j, 1),
                         GET_OBJ_VAL(j, 2), ((GET_OBJ_VAL(j, 2) + 1) / 2.0) * GET_OBJ_VAL(j, 1),
                         attack_hit_text[GET_OBJ_VAL(j, 3)].singular);
            break;
        case ITEM_ARMOR:
            send_to_char(ch, "CA-aplicada: [%d]\r\n", GET_OBJ_VAL(j, 0));
            break;
        case ITEM_CONTAINER:
            sprintbit(GET_OBJ_VAL(j, 1), container_bits, buf, sizeof(buf));
            send_to_char(ch, "Capacidade de peso: %d, Tipo de tranca: %s, Num da chave: %d, Cadáver: %s\r\n",
                         GET_OBJ_VAL(j, 0), buf, GET_OBJ_VAL(j, 2), YESNO(GET_OBJ_VAL(j, 3)));
            break;
        case ITEM_DRINKCON:
        case ITEM_FOUNTAIN:
            sprinttype(GET_OBJ_VAL(j, 2), drinks, buf, sizeof(buf));
            send_to_char(ch, "Capacidade: %d, Contém: %d, Envenenado: %s, Líquido: %s\r\n", GET_OBJ_VAL(j, 0),
                         GET_OBJ_VAL(j, 1), YESNO(GET_OBJ_VAL(j, 3)), buf);
            break;
        case ITEM_NOTE:
            send_to_char(ch, "Idioma: %d\r\n", GET_OBJ_VAL(j, 0));
            break;
        case ITEM_KEY: /* Nothing */
            break;
        case ITEM_FOOD:
            send_to_char(ch, "Mata fome: %d, Envenenada: %s\r\n", GET_OBJ_VAL(j, 0), YESNO(GET_OBJ_VAL(j, 3)));
            break;
        case ITEM_MONEY:
            send_to_char(ch, "Moedas: %d\r\n", GET_OBJ_VAL(j, 0));
            break;
        case ITEM_FURNITURE:
            send_to_char(ch, "Pode suportar: [%d] Núm. de pessoas em: [%d]\r\n", GET_OBJ_VAL(j, 0), GET_OBJ_VAL(j, 1));
            send_to_char(ch, "Ocupado por: ");
            for (tempch = OBJ_SAT_IN_BY(j); tempch; tempch = NEXT_SITTING(tempch))
                send_to_char(ch, "%s ", GET_NAME(tempch));
            send_to_char(ch, "\r\n");
            break;
        default:
            send_to_char(ch, "Valores 0-3: [%d] [%d] [%d] [%d]\r\n", GET_OBJ_VAL(j, 0), GET_OBJ_VAL(j, 1),
                         GET_OBJ_VAL(j, 2), GET_OBJ_VAL(j, 3));
            break;
    }

    if (j->contains) {
        int column;

        send_to_char(ch, "\r\nContents:%s", CCGRN(ch, C_NRM));
        column = 9; /* ^^^ strlen ^^^ */

        for (found = 0, j2 = j->contains; j2; j2 = j2->next_content) {
            column += send_to_char(ch, "%s %s", found++ ? "," : "", j2->short_description);
            if (column >= 62) {
                send_to_char(ch, "%s\r\n", j2->next_content ? "," : "");
                found = FALSE;
                column = 0;
            }
        }
        send_to_char(ch, "%s", CCNRM(ch, C_NRM));
    }

    found = FALSE;
    send_to_char(ch, "Afetações:");
    for (i = 0; i < MAX_OBJ_AFFECT; i++)
        if (j->affected[i].modifier) {
            sprinttype(j->affected[i].location, apply_types, buf, sizeof(buf));
            send_to_char(ch, "%s %+d to %s", found++ ? "," : "", j->affected[i].modifier, buf);
        }
    if (!found)
        send_to_char(ch, " Nenhuma");

    send_to_char(ch, "\r\n");

    /* check the object for a script */
    do_sstat_object(ch, j);
}

/**
 * Display effective emotions (hybrid: mood + relationship) of a mob toward a specific target.
 * Only available to LVL_GOD and above.
 */
static void do_stat_mob_emotions(struct char_data *ch, struct char_data *mob, struct char_data *target)
{
    if (!IS_MOB(mob)) {
        send_to_char(ch, "Effective emotions are only available for mobs.\r\n");
        return;
    }

    if (!mob->ai_data) {
        send_to_char(ch, "This mob has no AI data.\r\n");
        return;
    }

    if (!CONFIG_MOB_CONTEXTUAL_SOCIALS) {
        send_to_char(ch, "The emotion system is currently disabled.\r\n");
        return;
    }

    send_to_char(ch, "\r\n%s=== Effective Emotions of %s toward %s ===%s\r\n", CCYEL(ch, C_NRM), GET_NAME(mob),
                 GET_NAME(target), CCNRM(ch, C_NRM));
    send_to_char(ch, "%s(Hybrid system: Mood + Relationship modifier)%s\r\n\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));

    /* Display all 20 effective emotions using the hybrid system */
    int eff_fear = get_effective_emotion_toward(mob, target, EMOTION_TYPE_FEAR);
    int eff_anger = get_effective_emotion_toward(mob, target, EMOTION_TYPE_ANGER);
    int eff_happiness = get_effective_emotion_toward(mob, target, EMOTION_TYPE_HAPPINESS);
    int eff_sadness = get_effective_emotion_toward(mob, target, EMOTION_TYPE_SADNESS);

    send_to_char(ch, "%sBasic Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Fear:      [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_fear, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_fear, CCNRM(ch, C_NRM),
                 (eff_fear > mob->ai_data->emotion_fear)   ? "(relationship increases)"
                 : (eff_fear < mob->ai_data->emotion_fear) ? "(relationship decreases)"
                                                           : "");
    send_to_char(ch, "  Anger:     [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_anger, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_anger, CCNRM(ch, C_NRM),
                 (eff_anger > mob->ai_data->emotion_anger)   ? "(relationship increases)"
                 : (eff_anger < mob->ai_data->emotion_anger) ? "(relationship decreases)"
                                                             : "");
    send_to_char(ch, "  Happiness: [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_happiness, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_happiness, CCNRM(ch, C_NRM),
                 (eff_happiness > mob->ai_data->emotion_happiness)   ? "(relationship increases)"
                 : (eff_happiness < mob->ai_data->emotion_happiness) ? "(relationship decreases)"
                                                                     : "");
    send_to_char(ch, "  Sadness:   [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_sadness, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_sadness, CCNRM(ch, C_NRM),
                 (eff_sadness > mob->ai_data->emotion_sadness)   ? "(relationship increases)"
                 : (eff_sadness < mob->ai_data->emotion_sadness) ? "(relationship decreases)"
                                                                 : "");

    int eff_friendship = get_effective_emotion_toward(mob, target, EMOTION_TYPE_FRIENDSHIP);
    int eff_love = get_effective_emotion_toward(mob, target, EMOTION_TYPE_LOVE);
    int eff_trust = get_effective_emotion_toward(mob, target, EMOTION_TYPE_TRUST);
    int eff_loyalty = get_effective_emotion_toward(mob, target, EMOTION_TYPE_LOYALTY);

    send_to_char(ch, "\r\n%sSocial Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Friendship:[Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_friendship, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_friendship, CCNRM(ch, C_NRM),
                 (eff_friendship > mob->ai_data->emotion_friendship)   ? "(relationship increases)"
                 : (eff_friendship < mob->ai_data->emotion_friendship) ? "(relationship decreases)"
                                                                       : "");
    send_to_char(ch, "  Love:      [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_love, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_love, CCNRM(ch, C_NRM),
                 (eff_love > mob->ai_data->emotion_love)   ? "(relationship increases)"
                 : (eff_love < mob->ai_data->emotion_love) ? "(relationship decreases)"
                                                           : "");
    send_to_char(ch, "  Trust:     [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_trust, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_trust, CCNRM(ch, C_NRM),
                 (eff_trust > mob->ai_data->emotion_trust)   ? "(relationship increases)"
                 : (eff_trust < mob->ai_data->emotion_trust) ? "(relationship decreases)"
                                                             : "");
    send_to_char(ch, "  Loyalty:   [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_loyalty, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_loyalty, CCNRM(ch, C_NRM),
                 (eff_loyalty > mob->ai_data->emotion_loyalty)   ? "(relationship increases)"
                 : (eff_loyalty < mob->ai_data->emotion_loyalty) ? "(relationship decreases)"
                                                                 : "");

    int eff_curiosity = get_effective_emotion_toward(mob, target, EMOTION_TYPE_CURIOSITY);
    int eff_greed = get_effective_emotion_toward(mob, target, EMOTION_TYPE_GREED);
    int eff_pride = get_effective_emotion_toward(mob, target, EMOTION_TYPE_PRIDE);

    send_to_char(ch, "\r\n%sMotivational Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Curiosity: [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_curiosity, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_curiosity, CCNRM(ch, C_NRM),
                 (eff_curiosity > mob->ai_data->emotion_curiosity)   ? "(relationship increases)"
                 : (eff_curiosity < mob->ai_data->emotion_curiosity) ? "(relationship decreases)"
                                                                     : "");
    send_to_char(ch, "  Greed:     [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_greed, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_greed, CCNRM(ch, C_NRM),
                 (eff_greed > mob->ai_data->emotion_greed)   ? "(relationship increases)"
                 : (eff_greed < mob->ai_data->emotion_greed) ? "(relationship decreases)"
                                                             : "");
    send_to_char(ch, "  Pride:     [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_pride, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_pride, CCNRM(ch, C_NRM),
                 (eff_pride > mob->ai_data->emotion_pride)   ? "(relationship increases)"
                 : (eff_pride < mob->ai_data->emotion_pride) ? "(relationship decreases)"
                                                             : "");

    int eff_compassion = get_effective_emotion_toward(mob, target, EMOTION_TYPE_COMPASSION);
    int eff_envy = get_effective_emotion_toward(mob, target, EMOTION_TYPE_ENVY);

    send_to_char(ch, "\r\n%sEmpathic Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Compassion:[Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_compassion, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_compassion, CCNRM(ch, C_NRM),
                 (eff_compassion > mob->ai_data->emotion_compassion)   ? "(relationship increases)"
                 : (eff_compassion < mob->ai_data->emotion_compassion) ? "(relationship decreases)"
                                                                       : "");
    send_to_char(ch, "  Envy:      [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_envy, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_envy, CCNRM(ch, C_NRM),
                 (eff_envy > mob->ai_data->emotion_envy)   ? "(relationship increases)"
                 : (eff_envy < mob->ai_data->emotion_envy) ? "(relationship decreases)"
                                                           : "");

    int eff_courage = get_effective_emotion_toward(mob, target, EMOTION_TYPE_COURAGE);
    int eff_excitement = get_effective_emotion_toward(mob, target, EMOTION_TYPE_EXCITEMENT);

    send_to_char(ch, "\r\n%sArousal Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Courage:   [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_courage, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_courage, CCNRM(ch, C_NRM),
                 (eff_courage > mob->ai_data->emotion_courage)   ? "(relationship increases)"
                 : (eff_courage < mob->ai_data->emotion_courage) ? "(relationship decreases)"
                                                                 : "");
    send_to_char(ch, "  Excitement:[Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_excitement, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_excitement, CCNRM(ch, C_NRM),
                 (eff_excitement > mob->ai_data->emotion_excitement)   ? "(relationship increases)"
                 : (eff_excitement < mob->ai_data->emotion_excitement) ? "(relationship decreases)"
                                                                       : "");

    int eff_disgust = get_effective_emotion_toward(mob, target, EMOTION_TYPE_DISGUST);
    int eff_shame = get_effective_emotion_toward(mob, target, EMOTION_TYPE_SHAME);
    int eff_pain = get_effective_emotion_toward(mob, target, EMOTION_TYPE_PAIN);
    int eff_horror = get_effective_emotion_toward(mob, target, EMOTION_TYPE_HORROR);
    int eff_humiliation = get_effective_emotion_toward(mob, target, EMOTION_TYPE_HUMILIATION);

    send_to_char(ch, "\r\n%sNegative/Aversive Emotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Disgust:   [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_disgust, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_disgust, CCNRM(ch, C_NRM),
                 (eff_disgust > mob->ai_data->emotion_disgust)   ? "(relationship increases)"
                 : (eff_disgust < mob->ai_data->emotion_disgust) ? "(relationship decreases)"
                                                                 : "");
    send_to_char(ch, "  Shame:     [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_shame, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_shame, CCNRM(ch, C_NRM),
                 (eff_shame > mob->ai_data->emotion_shame)   ? "(relationship increases)"
                 : (eff_shame < mob->ai_data->emotion_shame) ? "(relationship decreases)"
                                                             : "");
    send_to_char(ch, "  Pain:      [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_pain, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_pain, CCNRM(ch, C_NRM),
                 (eff_pain > mob->ai_data->emotion_pain)   ? "(relationship increases)"
                 : (eff_pain < mob->ai_data->emotion_pain) ? "(relationship decreases)"
                                                           : "");
    send_to_char(ch, "  Horror:    [Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_horror, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_horror, CCNRM(ch, C_NRM),
                 (eff_horror > mob->ai_data->emotion_horror)   ? "(relationship increases)"
                 : (eff_horror < mob->ai_data->emotion_horror) ? "(relationship decreases)"
                                                               : "");
    send_to_char(ch, "  Humiliation:[Mood:%s%3d%s] -> [Effective:%s%3d%s] %s\r\n", CCCYN(ch, C_NRM),
                 mob->ai_data->emotion_humiliation, CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), eff_humiliation,
                 CCNRM(ch, C_NRM),
                 (eff_humiliation > mob->ai_data->emotion_humiliation)   ? "(relationship increases)"
                 : (eff_humiliation < mob->ai_data->emotion_humiliation) ? "(relationship decreases)"
                                                                         : "");

    send_to_char(ch,
                 "\r\n%sNote:%s Effective emotions are used in combat, shopping, quests, and other interactions.\r\n",
                 CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "%sExtreme States:%s Fear at 100 causes paralysis, Anger at 100 triggers berserk fury.\r\n",
                 CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "%sRelationships:%s Increase/decrease based on interaction memories with this target.\r\n",
                 CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));

    /* 4D Relational Decision Space display */
    send_to_char(ch, "\r\n%s=== 4D Relational Decision Space ===%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    struct emotion_4d_state state4d = compute_emotion_4d_state(mob, target);
    if (state4d.valid) {
        float coping = state4d.coping_potential;
        const char *profile_name =
            (mob->ai_data->emotional_profile >= 0 && mob->ai_data->emotional_profile < EMOTION_PROFILE_NUM)
                ? emotion_profile_types[mob->ai_data->emotional_profile]
                : "Unknown";
        send_to_char(ch, "Profile: %s%s%s   Coping Potential: %s%.1f%s\r\n", CCYEL(ch, C_NRM), profile_name,
                     CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), coping, CCNRM(ch, C_NRM));
        send_to_char(ch, "  %sDrift-adjusted projection%s   (M_profile + ΔM_personal) * E, pre-context:\r\n",
                     CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
        send_to_char(ch, "    Valence:     %s%+7.1f%s\r\n", CCCYN(ch, C_NRM), state4d.raw_valence, CCNRM(ch, C_NRM));
        send_to_char(ch, "    Arousal:     %s%+7.1f%s\r\n", CCCYN(ch, C_NRM), state4d.raw_arousal, CCNRM(ch, C_NRM));
        send_to_char(ch, "    Dominance:   %s%+7.1f%s  (perceived control / assertiveness bias)\r\n", CCCYN(ch, C_NRM),
                     state4d.raw_dominance, CCNRM(ch, C_NRM));
        send_to_char(ch, "    Affiliation: %s%+7.1f%s\r\n", CCCYN(ch, C_NRM), state4d.raw_affiliation,
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "  %sEffective state%s (after contextual modulation):\r\n", CCGRN(ch, C_NRM),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "    Valence:     %s%+7.1f%s  (shadow forecast bias applied)\r\n", CCYEL(ch, C_NRM),
                     state4d.valence, CCNRM(ch, C_NRM));
        send_to_char(ch, "    Arousal:     %s%+7.1f%s  (env intensity applied)\r\n", CCYEL(ch, C_NRM), state4d.arousal,
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "    Dominance:   %s%+7.1f%s  (coping potential additively blended)\r\n", CCYEL(ch, C_NRM),
                     state4d.dominance, CCNRM(ch, C_NRM));
        send_to_char(ch, "    Affiliation: %s%+7.1f%s  (relationship memory applied)\r\n", CCYEL(ch, C_NRM),
                     state4d.affiliation, CCNRM(ch, C_NRM));
    } else {
        send_to_char(ch, "  (4D state not available for this mob)\r\n");
    }
}

/**
 * resolve_entity_label() - Build a human-readable "Type:Name(#ID)[status]" label
 * for a MALP/MPLP agent or emotion-memory entity.
 *
 * When the entity is currently in the game world the label is:
 *   "Mob:Rei Welmar(#10000296)"   or   "Player:Alice(#5)"
 * When the entity has left (mob gone / player offline):
 *   "Mob:(#10000296)[gone]"       or   "Player:(#5)[offline]"
 *
 * @param buf       Output buffer of size ENTITY_LABEL_SIZE (or larger).
 * @param bufsz     Size of buf.
 * @param etype     ENTITY_TYPE_PLAYER or ENTITY_TYPE_MOB.
 * @param eid       Entity id (player idnum or mob script_id).
 */
#define ENTITY_LABEL_SIZE (MAX_NAME_LENGTH + 48)
static void resolve_entity_label(char *buf, size_t bufsz, int etype, long eid)
{
    const char *prefix = (etype == ENTITY_TYPE_PLAYER) ? "Player:" : "Mob:";
    const char *suffix = (etype == ENTITY_TYPE_PLAYER) ? "[offline]" : "[gone]";
    struct char_data *found = NULL;

    /* Species memory: the agent id is the mob prototype's vnum */
    if (etype == ENTITY_TYPE_MOB_SPECIES) {
        mob_rnum r = real_mobile((mob_vnum)eid);
        const char *n = (r != NOBODY) ? mob_proto[r].player.short_descr : NULL;
        snprintf(buf, bufsz, "Species:%s(v%ld)", (n && *n) ? n : "?", eid);
        return;
    }

    if (etype == ENTITY_TYPE_PLAYER) {
        for (struct char_data *c = character_list; c; c = c->next) {
            if (!IS_NPC(c) && GET_IDNUM(c) == eid) {
                found = c;
                break;
            }
        }
    } else {
        /* O(1) lookup by script id, without assigning ids to every mob as a side effect */
        found = find_char(eid);
        if (found && !IS_NPC(found))
            found = NULL;
    }

    if (found) {
        const char *n = GET_NAME(found);
        snprintf(buf, bufsz, "%s%s(#%ld)", prefix, (n && *n) ? n : "?", eid);
    } else {
        snprintf(buf, bufsz, "%s(#%ld)%s", prefix, eid, suffix);
    }
}

static void do_stat_malp(struct char_data *ch, struct char_data *mob)
{
    static const char *persist_names[] = {"LOW", "MEDIUM", "HIGH"};
    static const char *trait_names[] = {"AVOIDANCE",
                                        "APPROACH",
                                        "AROUSAL_BIAS",
                                        "EXHIBITION_RESPONSE",
                                        "MODESTY_RESPONSE",
                                        "MASCULINITY_RESPONSE",
                                        "FEMININITY_RESPONSE",
                                        "ANDROGYNY_TOLERANCE",
                                        "GENDER_NORM_SENSITIVITY",
                                        "DOMINANCE",
                                        "SUBMISSION",
                                        "AUTHORITY_RESPONSE",
                                        "STATUS_SENSITIVITY",
                                        "TRUST_BIAS",
                                        "SUSPICION_BIAS",
                                        "BETRAYAL_SENSITIVITY",
                                        "LOYALTY_EXPECTATION",
                                        "POLITENESS_RESPONSE",
                                        "RUDENESS_RESPONSE",
                                        "INGROUP_BIAS",
                                        "OUTGROUP_AVERSION",
                                        "NOVEL_AGENT_INTEREST",
                                        "RECIPROCITY_EXPECTATION",
                                        "GRATITUDE_RESPONSE",
                                        "REVENGE_TENDENCY",
                                        "FORGIVENESS_RATE",
                                        "EMPATHY_RESPONSE",
                                        "DISTRESS_AVERSION",
                                        "COMPASSION_BIAS"};
    int num_interact = (int)(sizeof(interact_type_names) / sizeof(interact_type_names[0]));

    if (!IS_MOB(mob)) {
        send_to_char(ch, "MALP data is only available for mobs.\r\n");
        return;
    }

    if (!mob->ai_data) {
        send_to_char(ch, "This mob has no AI data.\r\n");
        return;
    }

    time_t now = time(NULL);
    struct stat_outbuf out = {NULL, 0, 0};

    stat_outbuf_printf(&out, "\r\n%s=== MALP/MPLP Long-Term Memory: %s ===%s\r\n", CCYEL(ch, C_NRM), GET_NAME(mob),
                       CCNRM(ch, C_NRM));
    stat_outbuf_printf(&out, "MALP entries: %s%d%s   MPLP traits: %s%d%s\r\n", CCCYN(ch, C_NRM),
                       mob->ai_data->malp_count, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), mob->ai_data->mplp_count,
                       CCNRM(ch, C_NRM));

    /* ── MALP (explicit episodic memories) ── */
    if (mob->ai_data->malp_count == 0) {
        stat_outbuf_printf(&out, "\r\n%sMALP:%s (no explicit memories)\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    } else {
        stat_outbuf_printf(&out, "\r\n%sMALP – Explicit Episodic Memories:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
        for (int i = 0; i < mob->ai_data->malp_count; i++) {
            struct malp_entry *e = &mob->ai_data->malp[i];
            const char *iname = (e->interaction_type >= 0 && e->interaction_type < num_interact)
                                    ? interact_type_names[e->interaction_type]
                                    : "UNKNOWN";
            const char *pname =
                (e->persistence >= 0 && e->persistence < (int)(sizeof(persist_names) / sizeof(persist_names[0])))
                    ? persist_names[e->persistence]
                    : "?";
            long age_secs = (long)(now - e->timestamp);
            long age_h = age_secs / 3600;
            long age_m = (age_secs % 3600) / 60;
            long age_s = age_secs % 60;

            /* Resolve agent name for audit */
            char agent_label[ENTITY_LABEL_SIZE];
            resolve_entity_label(agent_label, sizeof(agent_label), e->agent_type, e->agent_id);

            stat_outbuf_printf(&out, " [%d] %-36s Itype:%-22s Persist:%-6s MajorEvt:%s\r\n", i + 1, agent_label, iname,
                               pname, e->major_event ? "YES" : "no");
            stat_outbuf_printf(&out,
                               "      Val:%s%+.2f%s  Int:%s%.2f%s  Sal:%.2f  Arousal:%.2f  "
                               "Rehearsal:%d  Recon:%d ticks  Age:%ldh%ldm%lds\r\n",
                               (e->valence < -0.1f)  ? CCRED(ch, C_NRM)
                               : (e->valence > 0.1f) ? CCGRN(ch, C_NRM)
                                                     : "",
                               e->valence, CCNRM(ch, C_NRM), (e->intensity > 0.6f) ? CCYEL(ch, C_NRM) : "",
                               e->intensity, CCNRM(ch, C_NRM), e->salience, e->arousal, e->rehearsal,
                               e->recon_ticks_left, age_h, age_m, age_s);
        }
    }

    /* ── MPLP (implicit trait memories) ── */
    if (mob->ai_data->mplp_count == 0) {
        stat_outbuf_printf(&out, "\r\n%sMPLP:%s (no implicit traits)\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
    } else {
        stat_outbuf_printf(&out, "\r\n%sMPLP – Implicit Trait Memories:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
        for (int i = 0; i < mob->ai_data->mplp_count; i++) {
            struct mplp_trait *t = &mob->ai_data->mplp[i];
            const char *tname =
                (t->trait_type >= 0 && t->trait_type < (int)(sizeof(trait_names) / sizeof(trait_names[0])))
                    ? trait_names[t->trait_type]
                    : "UNKNOWN";
            const char *pname =
                (t->persistence >= 0 && t->persistence < (int)(sizeof(persist_names) / sizeof(persist_names[0])))
                    ? persist_names[t->persistence]
                    : "?";
            long age_secs = (long)(now - t->last_updated);
            long age_h = age_secs / 3600;
            long age_m = (age_secs % 3600) / 60;
            long age_s = age_secs % 60;

            char anchor_buf[ENTITY_LABEL_SIZE];
            if (t->agent_type == ENTITY_TYPE_GLOBAL)
                snprintf(anchor_buf, sizeof(anchor_buf), "Context:global");
            else
                resolve_entity_label(anchor_buf, sizeof(anchor_buf), t->agent_type, t->anchor_agent_id);
            stat_outbuf_printf(&out, " [%d] %-36s Trait:%-24s Persist:%-6s Rehearsal:%d\r\n", i + 1, anchor_buf, tname,
                               pname, t->rehearsal_count);
            stat_outbuf_printf(&out, "      Mag:%s%.2f%s  BaseMag:%.2f  Val:%s%+.2f%s  Age:%ldh%ldm%lds\r\n",
                               (t->magnitude > 0.5f) ? CCYEL(ch, C_NRM) : "", t->magnitude, CCNRM(ch, C_NRM),
                               t->base_magnitude,
                               (t->valence < -0.1f)  ? CCRED(ch, C_NRM)
                               : (t->valence > 0.1f) ? CCGRN(ch, C_NRM)
                                                     : "",
                               t->valence, CCNRM(ch, C_NRM), age_h, age_m, age_s);
            /* Show non-zero contextual modifiers */
            {
                static const char *const ctx_labels[] = {"GLOBAL", "SOCIAL", "COMBAT", "TRADE", "QUEST", "MAGIC"};
                bool any_ctx = FALSE;
                for (int c = 1; c < MPLP_CTX_MAX; c++) {
                    if (t->ctx[c] != 0.0f) {
                        if (!any_ctx) {
                            stat_outbuf_printf(&out, "      Ctx:");
                            any_ctx = TRUE;
                        }
                        stat_outbuf_printf(&out, " %s%s%+.2f%s", ctx_labels[c],
                                           (t->ctx[c] < -0.1f)  ? CCRED(ch, C_NRM)
                                           : (t->ctx[c] > 0.1f) ? CCGRN(ch, C_NRM)
                                                                : "",
                                           t->ctx[c], CCNRM(ch, C_NRM));
                    }
                }
                if (any_ctx)
                    stat_outbuf_printf(&out, "\r\n");
            }
        }
    }

    stat_outbuf_printf(&out, "\r\n");

    /* Page the listing: hundreds of entries overflow the descriptor's output buffer */
    if (out.buf) {
        if (ch->desc)
            page_string(ch->desc, out.buf, TRUE);
        free(out.buf);
    }
}

static void do_stat_shadow(struct char_data *ch, struct char_data *mob)
{
    static const char *const action_names[] = {"MOVE",  "ATTACK", "FLEE", "USE_ITEM", "CAST_SPELL", "SOCIAL",
                                               "TRADE", "QUEST",  "WAIT", "FOLLOW",   "GROUP",      "GUARD"};
    int old_capacity, top_n, used[SHADOW_MAX_PROJECTIONS];
    struct shadow_context *ctx;

    if (!IS_MOB(mob)) {
        send_to_char(ch, "Shadow Timeline data is only available for mobs.\r\n");
        return;
    }

    if (!mob->ai_data) {
        send_to_char(ch, "This mob has no AI data.\r\n");
        return;
    }

    if (!MOB_FLAGGED(mob, MOB_SHADOWTIMELINE)) {
        send_to_char(ch, "%s does not use active deliberation (Shadow Timeline disabled).\r\n", GET_NAME(mob));
        return;
    }

    old_capacity = mob->ai_data->cognitive_capacity;
    ctx = shadow_init_context(mob);
    if (!ctx) {
        send_to_char(ch, "Failed to initialize Shadow Timeline context.\r\n");
        return;
    }

    (void)shadow_generate_projections(ctx);
    mob->ai_data->cognitive_capacity = old_capacity;

    send_to_char(ch, "\r\n%s=== Shadow Timeline Projections: %s ===%s\r\n", CCYEL(ch, C_NRM), GET_NAME(mob),
                 CCNRM(ch, C_NRM));
    send_to_char(ch, "Generated: %s%d%s  Budget(start): %s%d%s  SimBudget(end): %s%d%s\r\n", CCCYN(ch, C_NRM),
                 ctx->num_projections, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), old_capacity, CCNRM(ch, C_NRM),
                 CCCYN(ch, C_NRM), ctx->cognitive_budget, CCNRM(ch, C_NRM));

    if (ctx->num_projections <= 0) {
        send_to_char(ch, "No projections generated.\r\n\r\n");
        shadow_free_context(ctx);
        return;
    }

    memset(used, 0, sizeof(used));
    top_n = MIN(5, ctx->num_projections);
    send_to_char(ch, "Top %d scored projections:\r\n", top_n);

    for (int rank = 0; rank < top_n; rank++) {
        int best_idx = -1;
        int best_score = -1000000;
        struct shadow_projection *p;
        const char *action_name;
        const char *target_name = "none";
        char move_label[48];

        for (int i = 0; i < ctx->num_projections && i < SHADOW_MAX_PROJECTIONS; i++) {
            if (!used[i] && ctx->projections[i].outcome.score > best_score) {
                best_score = ctx->projections[i].outcome.score;
                best_idx = i;
            }
        }

        if (best_idx < 0)
            break;

        used[best_idx] = 1;
        p = &ctx->projections[best_idx];
        action_name =
            (p->action.type >= 0 && p->action.type < SHADOW_ACTION_MAX) ? action_names[p->action.type] : "UNKNOWN";
        /* MOVE projections are one per exit: show which way and where to */
        if (p->action.type == SHADOW_ACTION_MOVE && p->action.direction >= 0 && p->action.direction < NUM_OF_DIRS &&
            IN_ROOM(mob) != NOWHERE && EXIT(mob, p->action.direction) &&
            EXIT(mob, p->action.direction)->to_room != NOWHERE) {
            snprintf(move_label, sizeof(move_label), "%s->%d", dirs_pt[p->action.direction],
                     GET_ROOM_VNUM(EXIT(mob, p->action.direction)->to_room));
            target_name = move_label;
        } else if (p->action.target) {
            if (p->action.type == SHADOW_ACTION_USE_ITEM) {
                struct obj_data *target_obj = (struct obj_data *)p->action.target;
                if (target_obj && target_obj->short_description)
                    target_name = target_obj->short_description;
            } else if (p->action.type == SHADOW_ACTION_ATTACK || p->action.type == SHADOW_ACTION_CAST_SPELL ||
                       p->action.type == SHADOW_ACTION_SOCIAL || p->action.type == SHADOW_ACTION_TRADE ||
                       p->action.type == SHADOW_ACTION_QUEST || p->action.type == SHADOW_ACTION_FOLLOW ||
                       p->action.type == SHADOW_ACTION_GROUP) {
                struct char_data *target = (struct char_data *)p->action.target;
                if (target && GET_NAME(target))
                    target_name = GET_NAME(target);
            }
        }

        send_to_char(ch,
                     "  #%d [%2d] %-10s target:%-16s score:%4d danger:%3d reward:%3d horizon:%d cost:%d obvious:%s\r\n",
                     rank + 1, best_idx + 1, action_name, target_name, p->outcome.score, p->outcome.danger_level,
                     p->outcome.reward_level, p->horizon, p->total_cost, p->outcome.obvious ? "yes" : "no");
    }

    send_to_char(ch, "\r\n");
    shadow_free_context(ctx);
}

static void do_stat_character(struct char_data *ch, struct char_data *k)
{
    char buf[MAX_STRING_LENGTH];
    int i, i2, column, found = FALSE;
    struct obj_data *j;
    struct follow_type *fol;
    struct affected_type *aff;

    sprinttype(GET_SEX(k), genders, buf, sizeof(buf));
    send_to_char(ch, "%s %s '%s'  IDNum: [%5ld], In room [%5d], Loadroom : [%5d]\r\n", buf,
                 (!IS_NPC(k) ? "PC" : (!IS_MOB(k) ? "NPC" : "MOB")), GET_NAME(k),
                 IS_NPC(k) ? char_script_id(k) : GET_IDNUM(k), GET_ROOM_VNUM(IN_ROOM(k)),
                 IS_NPC(k) ? k->ai_data->guard_post : GET_LOADROOM(k));

    if (IS_MOB(k)) {
        send_to_char(ch, "Palavra-chave: %s, VNum: [%5d], RNum: [%5d]\r\n", k->player.name, GET_MOB_VNUM(k),
                     GET_MOB_RNUM(k));
        send_to_char(ch, "L-Des: %s", k->player.long_descr ? k->player.long_descr : "<Nenhuma>\r\n");
    }

    if (!IS_MOB(k))
        send_to_char(ch, "Título: %s\r\n", k->player.title ? k->player.title : "<Nenhum>");

    send_to_char(ch, "D-Des: %s", k->player.description ? k->player.description : "<Nenhuma>\r\n");

    sprinttype(k->player.chclass, pc_class_types, buf, sizeof(buf));
    send_to_char(ch, "%s%s, Lev: [%s%2d%s], XP: [%s%8ld%s], Align: [%4d]\r\n",
                 IS_NPC(k) ? "Mobile" : "Classe: ", IS_NPC(k) ? "" : buf, CCYEL(ch, C_NRM), GET_LEVEL(k),
                 CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), GET_EXP(k), CCNRM(ch, C_NRM), GET_ALIGNMENT(k));
    if (!IS_NPC(k)) {
        char buf1[64], buf2[64];

        strftime(buf1, sizeof(buf1), "%a %b %d %Y", localtime(&(k->player.time.birth)));
        strftime(buf2, sizeof(buf2), "%a %b %d %Y", localtime(&(k->player.time.logon)));

        send_to_char(ch, "Criado: [%s], Último Login: [%s]\r\n", buf1, buf2);

        send_to_char(ch, "Jogado: [%dh %dm], Idade: [%d], STL[%d]/per[%d]/NSTL[%d]", k->player.time.played / 3600,
                     (k->player.time.played % 3600) / 60, age(k)->year, GET_PRACTICES(k), int_app[GET_INT(k)].learn,
                     wis_app[GET_WIS(k)].bonus);
        /* Display OLC zone for immorts. */
        if (GET_LEVEL(k) >= LVL_BUILDER) {
            if (GET_OLC_ZONE(k) == AEDIT_PERMISSION)
                send_to_char(ch, ", OLC[%sAedit%s]", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
            else if (GET_OLC_ZONE(k) == HEDIT_PERMISSION)
                send_to_char(ch, ", OLC[%sHedit%s]", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
            else if (GET_OLC_ZONE(k) == ALL_PERMISSION)
                send_to_char(ch, ", OLC[%sAll%s]", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
            else if (GET_OLC_ZONE(k) == NOWHERE)
                send_to_char(ch, ", OLC[%sOFF%s]", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
            else
                send_to_char(ch, ", OLC[%s%d%s]", CCCYN(ch, C_NRM), GET_OLC_ZONE(k), CCNRM(ch, C_NRM));
        }
        send_to_char(ch, "\r\n");
    }
    send_to_char(ch,
                 "Str: [%s%d/%d%s]  Int: [%s%d%s]  Wis: [%s%d%s]  "
                 "Dex: [%s%d%s]  Con: [%s%d%s]  Cha: [%s%d%s]\r\n",
                 CCCYN(ch, C_NRM), GET_STR(k), GET_ADD(k), CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), GET_INT(k),
                 CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), GET_WIS(k), CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), GET_DEX(k),
                 CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), GET_CON(k), CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), GET_CHA(k),
                 CCNRM(ch, C_NRM));

    /**************************************************************************
     * Genética: Adiciona a exibição dos genes do mob.                      *
     * A linha só aparece se o alvo for um NPC com o sistema genético ativo.  *
     **************************************************************************/
    if (IS_NPC(k)) {
        send_to_char(ch, "Tendência Wimpy (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENWIMPY(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Loot (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENLOOT(k), CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Equip (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENEQUIP(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Uso (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENUSE(k), CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Roam (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENROAM(k), CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Grupo (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENGROUP(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Prevalencia de Bravura (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENBRAVE(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Trade (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENTRADE(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Postar Quest (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENQUEST(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Aventureiro (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENADVENTURER(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Follow (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENFOLLOW(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Tendência Healing (Genética): [%s%d%s]\r\n", CCCYN(ch, C_NRM), GET_GENHEALING(k),
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "Inteligência Emocional (Genética): [%s%d%s]\r\n", CCYEL(ch, C_NRM), GET_GENEMOTIONAL_IQ(k),
                     CCNRM(ch, C_NRM));

        /* Display Big Five (OCEAN) Personality Traits */
        if (k->ai_data) {
            send_to_char(ch, "%sBig Five (OCEAN) Personality:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
            /* Openness (O) - show Base / Builder / Mod / Final */
            {
                float o_base = k->ai_data->personality.openness;
                int o_bmod = k->ai_data->personality.openness_modifier;
                float o_final = sec_get_openness_final(k);
                float o_mod = o_final - o_base - (float)o_bmod / 100.0f;
                send_to_char(ch,
                             "  Openness      (O): base=%s%.2f%s builder=%s%+d%s sec_mod=%s%+.2f%s final=%s%.2f%s\r\n",
                             CCCYN(ch, C_NRM), o_base, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), o_bmod, CCNRM(ch, C_NRM),
                             CCGRN(ch, C_NRM), o_mod, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), o_final, CCNRM(ch, C_NRM));
            }
            /* Neuroticism (N) - show Base / Builder / SEC Mod / Final */
            {
                float n_base = k->ai_data->personality.neuroticism;
                int n_bmod = k->ai_data->personality.neuroticism_modifier;
                float n_final = sec_get_neuroticism_final(k);
                float n_mod = n_final - n_base - (float)n_bmod / 100.0f;
                send_to_char(ch,
                             "  Neuroticism   (N): base=%s%.2f%s builder=%s%+d%s sec_mod=%s%+.2f%s final=%s%.2f%s\r\n",
                             CCCYN(ch, C_NRM), n_base, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), n_bmod, CCNRM(ch, C_NRM),
                             CCGRN(ch, C_NRM), n_mod, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), n_final, CCNRM(ch, C_NRM));
            }
            /* Conscientiousness (C) - show Base / Builder / SEC Mod / Final */
            {
                float c_base = k->ai_data->personality.conscientiousness;
                int c_bmod = k->ai_data->personality.conscientiousness_modifier;
                float c_final = sec_get_conscientiousness_final(k);
                float c_mod = c_final - c_base - (float)c_bmod / 100.0f;
                send_to_char(
                    ch, "  Conscientiousness (C): base=%s%.2f%s builder=%s%+d%s sec_mod=%s%+.2f%s final=%s%.2f%s\r\n",
                    CCCYN(ch, C_NRM), c_base, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), c_bmod, CCNRM(ch, C_NRM),
                    CCGRN(ch, C_NRM), c_mod, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), c_final, CCNRM(ch, C_NRM));
            }
            /* Agreeableness (A) - show Base / Builder / SEC Mod / Final */
            {
                float a_base = k->ai_data->personality.agreeableness;
                int a_bmod = k->ai_data->personality.agreeableness_modifier;
                float a_final = sec_get_agreeableness_final(k);
                float a_mod = a_final - a_base - (float)a_bmod / 100.0f;
                send_to_char(ch,
                             "  Agreeableness (A): base=%s%.2f%s builder=%s%+d%s sec_mod=%s%+.2f%s final=%s%.2f%s\r\n",
                             CCCYN(ch, C_NRM), a_base, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), a_bmod, CCNRM(ch, C_NRM),
                             CCGRN(ch, C_NRM), a_mod, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), a_final, CCNRM(ch, C_NRM));
            }
            /* Extraversion (E) - show Base / Builder / SEC Mod / Final */
            {
                float e_base = k->ai_data->personality.extraversion;
                int e_bmod = k->ai_data->personality.extraversion_modifier;
                float e_final = sec_get_extraversion_final(k);
                float e_mod = e_final - e_base - (float)e_bmod / 100.0f;
                send_to_char(ch,
                             "  Extraversion  (E): base=%s%.2f%s builder=%s%+d%s sec_mod=%s%+.2f%s final=%s%.2f%s\r\n",
                             CCCYN(ch, C_NRM), e_base, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), e_bmod, CCNRM(ch, C_NRM),
                             CCGRN(ch, C_NRM), e_mod, CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), e_final, CCNRM(ch, C_NRM));
            }
        }

        /* Display Overall Mood */
        if (k->ai_data) {
            int mood = GET_MOB_MOOD(k);
            const char *mood_desc;
            const char *mood_color;

            if (mood > 70) {
                mood_desc = "Muito Feliz";
                mood_color = CCGRN(ch, C_NRM);
            } else if (mood > 40) {
                mood_desc = "Feliz";
                mood_color = CCGRN(ch, C_NRM);
            } else if (mood > 10) {
                mood_desc = "Contente";
                mood_color = CCYEL(ch, C_NRM);
            } else if (mood > -10) {
                mood_desc = "Neutro";
                mood_color = CCNRM(ch, C_NRM);
            } else if (mood > -40) {
                mood_desc = "Descontente";
                mood_color = CCYEL(ch, C_NRM);
            } else if (mood > -70) {
                mood_desc = "Irritado";
                mood_color = CCRED(ch, C_NRM);
            } else {
                mood_desc = "Muito Irritado";
                mood_color = CCRED(ch, C_NRM);
            }

            send_to_char(ch, "Humor Geral: [%s%s (%d)%s]\r\n", mood_color, mood_desc, mood, CCNRM(ch, C_NRM));
        }
        /* Display Emotional Profile if set */
        if (k->ai_data && k->ai_data->emotional_profile >= 0 && k->ai_data->emotional_profile <= 7) {
            send_to_char(ch, "Perfil Emocional: [%s%s%s]\r\n", CCYEL(ch, C_NRM),
                         emotion_profile_types[k->ai_data->emotional_profile], CCNRM(ch, C_NRM));
        }
        /* Display extreme emotional state timers */
        if (k->ai_data) {
            if (k->ai_data->berserk_timer > 0) {
                send_to_char(ch, "Estado de Fúria Berserker: [%s%d ticks%s]\r\n", CCRED(ch, C_NRM),
                             k->ai_data->berserk_timer, CCNRM(ch, C_NRM));
            }
            if (k->ai_data->paralyzed_timer > 0) {
                send_to_char(ch, "Paralisado por Medo: [%s%d ticks%s]\r\n", CCYEL(ch, C_NRM),
                             k->ai_data->paralyzed_timer, CCNRM(ch, C_NRM));
            }

            /* Display weather preferences */
            if (k->ai_data->preferred_weather_sky >= 0) {
                const char *weather_names[] = {"Cloudless", "Cloudy", "Raining", "Lightning", "Snowing"};
                if (k->ai_data->preferred_weather_sky <= 4) {
                    send_to_char(ch, "Clima Favorito: [%s%s%s]\r\n", CCCYN(ch, C_NRM),
                                 weather_names[k->ai_data->preferred_weather_sky], CCNRM(ch, C_NRM));
                }
            }
            if (k->ai_data->preferred_temperature_range >= 0) {
                const char *temp_names[] = {"Very Cold", "Cold", "Comfortable", "Hot", "Very Hot"};
                if (k->ai_data->preferred_temperature_range <= 4) {
                    send_to_char(ch, "Temperatura Favorita: [%s%s%s]\r\n", CCCYN(ch, C_NRM),
                                 temp_names[k->ai_data->preferred_temperature_range], CCNRM(ch, C_NRM));
                }
            }
            if (k->ai_data->native_climate >= 0) {
                const char *climate_names[] = {"Temperate", "Rainy", "Tropical", "Arctic", "Desert"};
                if (k->ai_data->native_climate <= 4) {
                    send_to_char(ch, "Clima Nativo: [%s%s%s]\r\n", CCCYN(ch, C_NRM),
                                 climate_names[k->ai_data->native_climate], CCNRM(ch, C_NRM));
                }
            }
            if (k->ai_data->seasonal_affective_trait > 0) {
                send_to_char(ch, "Transtorno Afetivo Sazonal: [%s%d%%%s]\r\n", CCYEL(ch, C_NRM),
                             k->ai_data->seasonal_affective_trait, CCNRM(ch, C_NRM));
            }
            if (k->ai_data->weather_exposure_hours > 0) {
                send_to_char(ch, "Horas de Exposição ao Clima: [%s%d horas%s]\r\n", CCNRM(ch, C_NRM),
                             k->ai_data->weather_exposure_hours, CCNRM(ch, C_NRM));
            }
        }
        /* Futuramente, podemos adicionar outros genes aqui. */
    }

    send_to_char(ch, "Hit p.:[%s%d/%d+%d%s]  Mana p.:[%s%d/%d+%d%s]  Move p.:[%s%d/%d+%d%s]\r\n", CCGRN(ch, C_NRM),
                 GET_HIT(k), GET_MAX_HIT(k), hit_gain(k), CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), GET_MANA(k),
                 GET_MAX_MANA(k), mana_gain(k), CCNRM(ch, C_NRM), CCGRN(ch, C_NRM), GET_MOVE(k), GET_MAX_MOVE(k),
                 move_gain(k), CCNRM(ch, C_NRM));

    send_to_char(ch, "Gold: [%9d], Bank: [%9d] (Total: %d), ", GET_GOLD(k), GET_BANK_GOLD(k),
                 GET_GOLD(k) + GET_BANK_GOLD(k));

    if (!IS_NPC(k))
        send_to_char(ch, "Screen %s[%s%d%sx%s%d%s]%s\r\n", CCCYN(ch, C_NRM), CCYEL(ch, C_NRM), GET_SCREEN_WIDTH(k),
                     CCNRM(ch, C_NRM), CCYEL(ch, C_NRM), GET_PAGE_LENGTH(k), CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));

    send_to_char(ch, "AC: [%d%+d/10], Hitroll: [%2d], Damroll: [%2d], Saving throws: [%d/%d/%d/%d/%d]\r\n", GET_AC(k),
                 dex_app[GET_DEX(k)].defensive, k->points.hitroll, k->points.damroll, GET_SAVE(k, 0), GET_SAVE(k, 1),
                 GET_SAVE(k, 2), GET_SAVE(k, 3), GET_SAVE(k, 4));

    sprinttype(GET_POS(k), position_types, buf, sizeof(buf));
    send_to_char(ch, "Pos: %s, Fighting: %s", buf, FIGHTING(k) ? GET_NAME(FIGHTING(k)) : "Nobody");

    if (IS_NPC(k))
        send_to_char(ch, ", Attack type: %s", attack_hit_text[(int)k->mob_specials.attack_type].singular);

    if (k->desc) {
        sprinttype(STATE(k->desc), connected_types, buf, sizeof(buf));
        send_to_char(ch, ", Connected: %s", buf);
    }

    if (IS_NPC(k)) {
        sprinttype(k->mob_specials.default_pos, position_types, buf, sizeof(buf));
        send_to_char(ch, ", Default position: %s\r\n", buf);
        sprintbitarray(MOB_FLAGS(k), action_bits, PM_ARRAY_MAX, buf);
        send_to_char(ch, "NPC flags: %s%s%s\r\n", CCCYN(ch, C_NRM), buf, CCNRM(ch, C_NRM));
    } else {
        send_to_char(ch, ", Idle Timer (in tics) [%d]\r\n", k->char_specials.timer);

        sprintbitarray(PLR_FLAGS(k), player_bits, PM_ARRAY_MAX, buf);
        send_to_char(ch, "PLR: %s%s%s\r\n", CCCYN(ch, C_NRM), buf, CCNRM(ch, C_NRM));

        sprintbitarray(PRF_FLAGS(k), preference_bits, PR_ARRAY_MAX, buf);
        send_to_char(ch, "PRF: %s%s%s\r\n", CCGRN(ch, C_NRM), buf, CCNRM(ch, C_NRM));

        sprintbitarray(WAS_FLAGS(k), pc_class_types, RM_ARRAY_MAX, buf);
        send_to_char(ch, "WAS: %s%s%s\r\n", CCGRN(ch, C_NRM), buf, CCNRM(ch, C_NRM));

        send_to_char(ch, "Quest Points: [%9d] Quests Completed: [%5d]\r\n", GET_QUESTPOINTS(k), GET_NUM_QUESTS(k));
        if (GET_QUEST(k) != NOTHING)
            send_to_char(ch, "Current Quest: [%5d] Time Left: [%5d]\r\n", GET_QUEST(k), GET_QUEST_TIME(k));
        send_to_char(ch, "Incarnations: [%3d Enc.]\r\n", GET_REMORT(k));
    }

    if (IS_MOB(k))
        send_to_char(ch, "Mob Spec-Proc: %s, NPC Bare Hand Dam: %dd%d\r\n",
                     (mob_index[GET_MOB_RNUM(k)].func ? get_spec_func_name(mob_index[GET_MOB_RNUM(k)].func) : "None"),
                     k->mob_specials.damnodice, k->mob_specials.damsizedice);

    for (i = 0, j = k->carrying; j; j = j->next_content, i++)
        ;
    send_to_char(ch, "Carried: weight: %d, items: %d; Items in: inventory: %d, ", IS_CARRYING_W(k), IS_CARRYING_N(k),
                 i);

    for (i = 0, i2 = 0; i < NUM_WEARS; i++)
        if (GET_EQ(k, i))
            i2++;
    send_to_char(ch, "eq: %d\r\n", i2);

    if (!IS_NPC(k))
        send_to_char(ch, "Hunger: %d, Thirst: %d, Drunk: %d\r\n", GET_COND(k, HUNGER), GET_COND(k, THIRST),
                     GET_COND(k, DRUNK));

    column = send_to_char(ch, "Master is: %s, Followers are:", k->master ? GET_NAME(k->master) : "<none>");
    if (!k->followers)
        send_to_char(ch, " <none>\r\n");
    else {
        for (fol = k->followers; fol; fol = fol->next) {
            column += send_to_char(ch, "%s %s", found++ ? "," : "", PERS(fol->follower, ch));
            if (column >= 62) {
                send_to_char(ch, "%s\r\n", fol->next ? "," : "");
                found = FALSE;
                column = 0;
            }
        }
        if (column != 0)
            send_to_char(ch, "\r\n");
    }

    /* Display group moral reputation if in a group */
    if (k->group && k->group->leader) {
        send_to_char(ch, "%sGroup Moral Reputation:%s %d/100 (Guilty:%d Good:%d)%s\r\n", CCYEL(ch, C_NRM),
                     CCNRM(ch, C_NRM), k->group->moral_reputation, k->group->collective_guilt_count,
                     k->group->collective_good_count, k->group->leader == k ? " [LEADER]" : "");
    }

    /* Showing the bitvector */
    sprintbitarray(AFF_FLAGS(k), affected_bits, AF_ARRAY_MAX, buf);
    send_to_char(ch, "AFF: %s%s%s\r\n", CCYEL(ch, C_NRM), buf, CCNRM(ch, C_NRM));

    /* Routine to show what spells a char is affected by */
    if (k->affected) {
        for (aff = k->affected; aff; aff = aff->next) {
            send_to_char(ch, "SPL: (%3dhr) %s%-21s%s ", aff->duration + 1, CCCYN(ch, C_NRM), get_spell_name(aff->spell),
                         CCNRM(ch, C_NRM));

            if (aff->modifier) {
                if (!IS_SET_AR(aff->bitvector, AFF_PROTECT))
                    send_to_char(ch, "%+d to %s", aff->modifier, apply_types[(int)aff->location]);
                else
                    send_to_char(ch, "%d%% resist spell (%d): '%s'", aff->modifier, aff->location,
                                 get_spell_name(aff->location));
            }

            if (aff->bitvector[0] || aff->bitvector[1] || aff->bitvector[2] || aff->bitvector[3]) {
                if (aff->modifier)
                    send_to_char(ch, ", ");
                for (i = 1; i < NUM_AFF_FLAGS; i++) {
                    if (IS_SET_AR(aff->bitvector, i)) {
                        send_to_char(ch, "sets %s, ", affected_bits[i]);
                    }
                }
            }
            send_to_char(ch, "\r\n");
        }
    }
    if (!IS_NPC(k) && (GET_LEVEL(k) >= LVL_IMMORT)) {
        if (POOFIN(k))
            send_to_char(ch, "%sPOOFIN:  %s%s %s%s\r\n", QYEL, QCYN, GET_NAME(k), POOFIN(k), QNRM);
        else
            send_to_char(ch, "%sPOOFIN:  %s%s appears with an ear-splitting bang.%s\r\n", QYEL, QCYN, GET_NAME(k),
                         QNRM);

        if (POOFOUT(k))
            send_to_char(ch, "%sPOOFOUT: %s%s %s%s\r\n", QYEL, QCYN, GET_NAME(k), POOFOUT(k), QNRM);
        else
            send_to_char(ch, "%sPOOFOUT: %s%s disappears in a puff of smoke.%s\r\n", QYEL, QCYN, GET_NAME(k), QNRM);
    }
    if (!IS_NPC(k)) {
        send_to_char(ch, "Hometown: %d\r\n", GET_ROOM_VNUM(GET_HOMETOWN(k)));
        send_to_char(ch, "Karma: %'d, Reputation: %d\r\n", GET_KARMA(k), GET_REPUTATION(k));
    } else if (IS_MOB(k)) {
        /* Display mob reputation */
        send_to_char(ch, "Reputation: %d\r\n", GET_REPUTATION(k));
    }
    if (IS_MOB(k) && k->ai_data && CONFIG_MOB_CONTEXTUAL_SOCIALS) {
        /* Display mob emotions when experimental feature is enabled */
        send_to_char(ch, "%sEmotions:%s\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
        send_to_char(ch, "  Basic: Fear[%s%d%s] Anger[%s%d%s] Happiness[%s%d%s] Sadness[%s%d%s]\r\n", CCCYN(ch, C_NRM),
                     k->ai_data->emotion_fear, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_anger,
                     CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_happiness, CCNRM(ch, C_NRM),
                     CCCYN(ch, C_NRM), k->ai_data->emotion_sadness, CCNRM(ch, C_NRM));
        send_to_char(ch, "  Social: Friendship[%s%d%s] Love[%s%d%s] Trust[%s%d%s] Loyalty[%s%d%s]\r\n",
                     CCCYN(ch, C_NRM), k->ai_data->emotion_friendship, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM),
                     k->ai_data->emotion_love, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_trust,
                     CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_loyalty, CCNRM(ch, C_NRM));
        send_to_char(ch, "  Motivational: Curiosity[%s%d%s] Greed[%s%d%s] Pride[%s%d%s]\r\n", CCCYN(ch, C_NRM),
                     k->ai_data->emotion_curiosity, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_greed,
                     CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_pride, CCNRM(ch, C_NRM));
        send_to_char(ch, "  Empathic: Compassion[%s%d%s] Envy[%s%d%s]\r\n", CCCYN(ch, C_NRM),
                     k->ai_data->emotion_compassion, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_envy,
                     CCNRM(ch, C_NRM));
        send_to_char(ch, "  Arousal: Courage[%s%d%s] Excitement[%s%d%s]\r\n", CCCYN(ch, C_NRM),
                     k->ai_data->emotion_courage, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_excitement,
                     CCNRM(ch, C_NRM));

        /* Display 4D arousal (contextually deformed) — consistent with SEC */
        {
            float arousal4d = k->ai_data->last_4d_state.valid ? k->ai_data->last_4d_state.arousal / 100.0f : 0.0f;
            send_to_char(ch,
                         "  %s4D Arousal: [%s%.2f%s]%s (contextually deformed; raw emotions: Fear:%d Anger:%d "
                         "Horror:%d Pain:%d Happiness:%d Excitement:%d Courage:%d)\r\n",
                         CCYEL(ch, C_NRM), CCCYN(ch, C_NRM), arousal4d, CCYEL(ch, C_NRM), CCNRM(ch, C_NRM),
                         k->ai_data->emotion_fear, k->ai_data->emotion_anger, k->ai_data->emotion_horror,
                         k->ai_data->emotion_pain, k->ai_data->emotion_happiness, k->ai_data->emotion_excitement,
                         k->ai_data->emotion_courage);
        }
        send_to_char(
            ch,
            "  Negative/aversive: Disgust[%s%d%s] Shame[%s%d%s] Pain[%s%d%s] Horror[%s%d%s] Humiliation[%s%d%s]\r\n",
            CCCYN(ch, C_NRM), k->ai_data->emotion_disgust, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM),
            k->ai_data->emotion_shame, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM), k->ai_data->emotion_pain, CCNRM(ch, C_NRM),
            CCCYN(ch, C_NRM), k->ai_data->emotion_horror, CCNRM(ch, C_NRM), CCCYN(ch, C_NRM),
            k->ai_data->emotion_humiliation, CCNRM(ch, C_NRM));

        /* Display emotion memory history */
        {
            int i, memory_count = 0;
            time_t current_time = time(0);
            int num_interactions = (int)(sizeof(interact_type_names) / sizeof(interact_type_names[0]));

            /* Safety check: ensure memory_index is within valid range */
            if (k->ai_data->memory_index < 0 || k->ai_data->memory_index >= EMOTION_MEMORY_SIZE) {
                k->ai_data->memory_index = 0;
            }

            /* Count valid memories */
            for (i = 0; i < EMOTION_MEMORY_SIZE; i++) {
                if (k->ai_data->memories[i].timestamp > 0) {
                    memory_count++;
                }
            }

            if (memory_count > 0) {
                send_to_char(ch, "%sEmotion Memory:%s (%d/%d slots used)\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM),
                             memory_count, EMOTION_MEMORY_SIZE);

                /* Display memories in chronological order (oldest to newest) */
                for (i = 0; i < EMOTION_MEMORY_SIZE; i++) {
                    /* Calculate actual index considering circular buffer */
                    int idx = (k->ai_data->memory_index + i) % EMOTION_MEMORY_SIZE;
                    struct emotion_memory *mem = &k->ai_data->memories[idx];

                    if (mem->timestamp > 0) {
                        int age_seconds = current_time - mem->timestamp;
                        int age_minutes = age_seconds / 60;
                        const char *interaction_name =
                            (mem->interaction_type >= 0 && mem->interaction_type < num_interactions)
                                ? interact_type_names[mem->interaction_type]
                                : "Unknown";

                        /* Try to resolve entity name */
                        char entity_name[ENTITY_LABEL_SIZE];
                        resolve_entity_label(entity_name, sizeof(entity_name), mem->entity_type, mem->entity_id);

                        /* Build emotion display - show all significant emotion values */
                        char emotion_buf[512];
                        size_t offset = 0;
                        int has_emotions = 0;

                        /* Show all 20 emotions that have non-zero values */
                        if (mem->fear_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Fear:%d",
                                             mem->fear_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->anger_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Anger:%d",
                                             mem->anger_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->happiness_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Happy:%d",
                                             mem->happiness_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->sadness_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Sad:%d",
                                             mem->sadness_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->friendship_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Friend:%d",
                                             mem->friendship_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->love_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Love:%d",
                                             mem->love_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->trust_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Trust:%d",
                                             mem->trust_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->loyalty_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Loyal:%d",
                                             mem->loyalty_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->curiosity_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Curious:%d",
                                             mem->curiosity_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->greed_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Greed:%d",
                                             mem->greed_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->pride_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Pride:%d",
                                             mem->pride_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->compassion_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Compassion:%d",
                                             mem->compassion_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->envy_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Envy:%d",
                                             mem->envy_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->courage_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Courage:%d",
                                             mem->courage_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->excitement_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Excited:%d",
                                             mem->excitement_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->disgust_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Disgust:%d",
                                             mem->disgust_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->shame_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Shame:%d",
                                             mem->shame_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->pain_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Pain:%d",
                                             mem->pain_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->horror_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Horror:%d",
                                             mem->horror_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }
                        if (mem->humiliation_level > 0) {
                            int n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " Humiliated:%d",
                                             mem->humiliation_level);
                            if (n > 0 && offset + n < sizeof(emotion_buf)) {
                                offset += n;
                                has_emotions = 1;
                            }
                        }

                        /* Build interaction details with social name if applicable */
                        char interaction_details[128];
                        /* Ensure social_name is null-terminated and safe to use */
                        if (mem->social_name[0] != '\0') {
                            /* Add safety check - ensure social_name is properly terminated */
                            mem->social_name[sizeof(mem->social_name) - 1] = '\0';
                            snprintf(interaction_details, sizeof(interaction_details), "%s(%s)", interaction_name,
                                     mem->social_name);
                        } else {
                            snprintf(interaction_details, sizeof(interaction_details), "%s", interaction_name);
                        }

                        send_to_char(ch, "  [%s%2d min ago%s] %s %s%-18s%s%s\r\n", CCGRN(ch, C_NRM), age_minutes,
                                     CCNRM(ch, C_NRM), entity_name, CCYEL(ch, C_NRM), interaction_details,
                                     CCNRM(ch, C_NRM), mem->major_event ? " [MAJOR]" : "");
                        if (has_emotions) {
                            send_to_char(ch, "      %sEmotions:%s%s\r\n", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM),
                                         emotion_buf);
                        }

                        /* Display moral judgment information if present */
                        if (mem->moral_action_type >= 0 && mem->moral_was_guilty >= 0) {
                            const char *action_names[] = {"None",    "Attack", "Steal",   "Help",
                                                          "Heal",    "Trade",  "Deceive", "Sacrifice",
                                                          "Abandon", "Betray", "Defend",  "Unknown"};
                            int action_idx = (mem->moral_action_type >= 0 && mem->moral_action_type <= 10)
                                                 ? mem->moral_action_type
                                                 : 11;
                            const char *guilt_str = mem->moral_was_guilty ? "Guilty" : "Innocent";

                            send_to_char(ch, "      %sMoral:%s %s, %s, Blame:%d, Severity:%d, Regret:%d\r\n",
                                         CCMAG(ch, C_NRM), CCNRM(ch, C_NRM), action_names[action_idx], guilt_str,
                                         mem->moral_blameworthiness, mem->moral_outcome_severity,
                                         mem->moral_regret_level);
                        }
                    }
                }
            } else {
                send_to_char(ch, "%sEmotion Memory:%s No interactions recorded yet\r\n", CCYEL(ch, C_NRM),
                             CCNRM(ch, C_NRM));
            }
        }

        /* Display active emotion memory (actions performed by this mob) */
        {
            int i, active_count = 0;
            time_t current_time = time(0);
            int num_interactions = (int)(sizeof(interact_type_names) / sizeof(interact_type_names[0]));

            /* Safety check */
            if (k->ai_data->active_memory_index < 0 || k->ai_data->active_memory_index >= EMOTION_MEMORY_SIZE)
                k->ai_data->active_memory_index = 0;

            for (i = 0; i < EMOTION_MEMORY_SIZE; i++) {
                if (k->ai_data->active_memories[i].timestamp > 0)
                    active_count++;
            }

            if (active_count > 0) {
                send_to_char(ch, "%sActive Memory:%s (%d/%d slots used)\r\n", CCMAG(ch, C_NRM), CCNRM(ch, C_NRM),
                             active_count, EMOTION_MEMORY_SIZE);

                for (i = 0; i < EMOTION_MEMORY_SIZE; i++) {
                    int idx = (k->ai_data->active_memory_index + i) % EMOTION_MEMORY_SIZE;
                    struct emotion_memory *mem = &k->ai_data->active_memories[idx];

                    if (mem->timestamp > 0) {
                        int age_seconds = current_time - mem->timestamp;
                        int age_minutes = age_seconds / 60;
                        const char *interaction_name =
                            (mem->interaction_type >= 0 && mem->interaction_type < num_interactions)
                                ? interact_type_names[mem->interaction_type]
                                : "Unknown";

                        /* Resolve target name */
                        char entity_name[ENTITY_LABEL_SIZE];
                        resolve_entity_label(entity_name, sizeof(entity_name), mem->entity_type, mem->entity_id);

                        /* Build emotion string */
                        char emotion_buf[512];
                        size_t offset = 0;
                        int has_emotions = 0;
#define AME(field, label)                                                                                              \
    if (mem->field > 0) {                                                                                              \
        int _n = snprintf(emotion_buf + offset, sizeof(emotion_buf) - offset, " " label ":%d", mem->field);            \
        if (_n > 0 && offset + _n < sizeof(emotion_buf)) {                                                             \
            offset += _n;                                                                                              \
            has_emotions = 1;                                                                                          \
        }                                                                                                              \
    }
                        AME(fear_level, "Fear")
                        AME(anger_level, "Anger")
                        AME(happiness_level, "Happy")
                        AME(sadness_level, "Sad")
                        AME(friendship_level, "Friend")
                        AME(love_level, "Love")
                        AME(trust_level, "Trust")
                        AME(loyalty_level, "Loyal")
                        AME(curiosity_level, "Curious")
                        AME(greed_level, "Greed")
                        AME(pride_level, "Pride")
                        AME(compassion_level, "Compassion")
                        AME(envy_level, "Envy")
                        AME(courage_level, "Courage")
                        AME(excitement_level, "Excited")
                        AME(disgust_level, "Disgust")
                        AME(shame_level, "Shame")
                        AME(pain_level, "Pain")
                        AME(horror_level, "Horror")
                        AME(humiliation_level, "Humiliated")
#undef AME
                        /* Build interaction label */
                        char interaction_details[128];
                        if (mem->social_name[0] != '\0') {
                            mem->social_name[sizeof(mem->social_name) - 1] = '\0';
                            snprintf(interaction_details, sizeof(interaction_details), "%s(%s)", interaction_name,
                                     mem->social_name);
                        } else {
                            snprintf(interaction_details, sizeof(interaction_details), "%s", interaction_name);
                        }

                        send_to_char(ch, "  [%s%2d min ago%s] actor->%s %s%-18s%s%s\r\n", CCGRN(ch, C_NRM), age_minutes,
                                     CCNRM(ch, C_NRM), entity_name, CCMAG(ch, C_NRM), interaction_details,
                                     CCNRM(ch, C_NRM), mem->major_event ? " [MAJOR]" : "");
                        if (has_emotions)
                            send_to_char(ch, "      %sEmotions:%s%s\r\n", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM),
                                         emotion_buf);

                        if (mem->moral_action_type >= 0 && mem->moral_was_guilty >= 0) {
                            const char *action_names[] = {"None",    "Attack", "Steal",   "Help",
                                                          "Heal",    "Trade",  "Deceive", "Sacrifice",
                                                          "Abandon", "Betray", "Defend",  "Unknown"};
                            int action_idx = (mem->moral_action_type >= 0 && mem->moral_action_type <= 10)
                                                 ? mem->moral_action_type
                                                 : 11;
                            send_to_char(ch, "      %sMoral:%s %s, %s, Blame:%d, Severity:%d, Regret:%d\r\n",
                                         CCMAG(ch, C_NRM), CCNRM(ch, C_NRM), action_names[action_idx],
                                         mem->moral_was_guilty ? "Guilty" : "Innocent", mem->moral_blameworthiness,
                                         mem->moral_outcome_severity, mem->moral_regret_level);
                        }
                    }
                }
            } else {
                send_to_char(ch, "%sActive Memory:%s No actions recorded yet\r\n", CCMAG(ch, C_NRM), CCNRM(ch, C_NRM));
            }
        }
    }
    /* check mobiles for a script */
    do_sstat_character(ch, k);
    if (SCRIPT_MEM(k)) {
        struct script_memory *mem = SCRIPT_MEM(k);
        send_to_char(ch, "Script memory:\r\n  Remember             Command\r\n");
        while (mem) {
            struct char_data *mc = find_char(mem->id);
            if (!mc)
                send_to_char(ch, "  ** Corrupted!\r\n");
            else {
                if (mem->cmd)
                    send_to_char(ch, "  %-20.20s%s\r\n", GET_NAME(mc), mem->cmd);
                else
                    send_to_char(ch, "  %-20.20s <default>\r\n", GET_NAME(mc));
            }
            mem = mem->next;
        }
    }
    if (!(IS_NPC(k))) {
        /* this is a PC, display their global variables */
        if (k->script && k->script->global_vars) {
            struct trig_var_data *tv;
            char uname[MAX_INPUT_LENGTH];

            send_to_char(ch, "Global Variables:\r\n");

            /* currently, variable context for players is always 0, so it is
               not displayed here. in the future, this might change */
            for (tv = k->script->global_vars; tv; tv = tv->next) {
                if (*(tv->value) == UID_CHAR) {
                    find_uid_name(tv->value, uname, sizeof(uname));
                    send_to_char(ch, "    %10s:  [UID]: %s\r\n", tv->name, uname);
                } else
                    send_to_char(ch, "    %10s:  %s\r\n", tv->name, tv->value);
            }
        }
    }
}

ACMD(do_stat)
{
    char buf1[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];
    struct char_data *victim;
    struct obj_data *object;
    struct room_data *room;

    half_chop(argument, buf1, buf2);

    if (!*buf1) {
        send_to_char(ch, "Stats on who or what or where?\r\n");
        return;
    } else if (is_abbrev(buf1, "room")) {
        if (!*buf2)
            room = &world[IN_ROOM(ch)];
        else {
            room_rnum rnum = real_room(atoi(buf2));
            if (rnum == NOWHERE) {
                send_to_char(ch, "Esta não é uma sala válida.\r\n");
                return;
            }
            room = &world[rnum];
        }
        do_stat_room(ch, room);
    } else if (is_abbrev(buf1, "mob")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de qual mobile?\r\n");
        else {
            if ((victim = get_char_vis(ch, buf2, NULL, FIND_CHAR_WORLD)) != NULL)
                do_stat_character(ch, victim);
            else
                send_to_char(ch, "Nenhum mobile assim por aqui.\r\n");
        }
    } else if (is_abbrev(buf1, "player")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de qual jogador?\r\n");
        else {
            if ((victim = get_player_vis(ch, buf2, NULL, FIND_CHAR_WORLD)) != NULL)
                do_stat_character(ch, victim);
            else
                send_to_char(ch, "Nenhum jogador assim por aqui.\r\n");
        }
    } else if (is_abbrev(buf1, "file")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de qual jogador?\r\n");
        else if ((victim = get_player_vis(ch, buf2, NULL, FIND_CHAR_WORLD)) != NULL)
            do_stat_character(ch, victim);
        else {
            CREATE(victim, struct char_data, 1);
            clear_char(victim);
            CREATE(victim->player_specials, struct player_special_data, 1);
            new_mobile_data(victim);
            if (load_char(buf2, victim) >= 0) {
                char_to_room(victim, 0);
                if (GET_LEVEL(victim) > GET_LEVEL(ch))
                    send_to_char(ch, "Desculpe, você não pode fazer isso.\r\n");
                else
                    do_stat_character(ch, victim);
                extract_char_final(victim);
            } else {
                send_to_char(ch, "There is no such player.\r\n");
                free_char(victim);
            }
        }
    } else if (is_abbrev(buf1, "object")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de qual objeto?\r\n");
        else {
            if ((object = get_obj_vis(ch, buf2, NULL)) != NULL)
                do_stat_object(ch, object);
            else
                send_to_char(ch, "Nenhum objeto assim por aqui.\r\n");
        }
    } else if (is_abbrev(buf1, "zone")) {
        if (!*buf2) {
            print_zone(ch, zone_table[world[IN_ROOM(ch)].zone].number);
            return;
        } else {
            print_zone(ch, atoi(buf2));
            return;
        }
    } else if (is_abbrev(buf1, "malp")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de MALP de qual mobile?\r\n");
        else {
            if ((victim = get_char_vis(ch, buf2, NULL, FIND_CHAR_WORLD)) != NULL)
                do_stat_malp(ch, victim);
            else
                send_to_char(ch, "Nenhum mobile assim por aqui.\r\n");
        }
    } else if (is_abbrev(buf1, "shadow")) {
        if (!*buf2)
            send_to_char(ch, "Estatísticas de Shadow Timeline de qual mobile?\r\n");
        else {
            if ((victim = get_char_vis(ch, buf2, NULL, FIND_CHAR_WORLD)) != NULL)
                do_stat_shadow(ch, victim);
            else
                send_to_char(ch, "Nenhum mobile assim por aqui.\r\n");
        }
    } else {
        char *name = buf1;
        int number = get_number(&name);

        /* Check if second argument is "emotions" for emotion display */
        if (*buf2 && is_abbrev(buf2, "emotions")) {
            /* Find the mob to display emotions for */
            victim = NULL;
            if ((victim = get_char_vis(ch, name, &number, FIND_CHAR_ROOM)) != NULL ||
                (victim = get_char_vis(ch, name, &number, FIND_CHAR_WORLD)) != NULL) {

                /* Check if user has permission */
                if (GET_LEVEL(ch) < LVL_GOD) {
                    send_to_char(ch, "Você precisa ser nível GOD ou superior para ver emoções efetivas.\r\n");
                    return;
                }

                /* Display effective emotions toward the command issuer */
                do_stat_mob_emotions(ch, victim, ch);
            } else {
                send_to_char(ch, "Nenhum mobile assim por aqui.\r\n");
            }
        } else if ((object = get_obj_in_equip_vis(ch, name, &number, ch->equipment)) != NULL)
            do_stat_object(ch, object);
        else if ((object = get_obj_in_list_vis(ch, name, &number, ch->carrying)) != NULL)
            do_stat_object(ch, object);
        else if ((victim = get_char_vis(ch, name, &number, FIND_CHAR_ROOM)) != NULL)
            do_stat_character(ch, victim);
        else if ((object = get_obj_in_list_vis(ch, name, &number, world[IN_ROOM(ch)].contents)) != NULL)
            do_stat_object(ch, object);
        else if ((victim = get_char_vis(ch, name, &number, FIND_CHAR_WORLD)) != NULL)
            do_stat_character(ch, victim);
        else if ((object = get_obj_vis(ch, name, &number)) != NULL)
            do_stat_object(ch, object);
        else
            send_to_char(ch, "Nothing around by that name.\r\n");
    }
}

ACMD(do_shutdown)
{
    char arg[MAX_INPUT_LENGTH];

    if (subcmd != SCMD_SHUTDOWN) {
        send_to_char(ch, "If you want to shut something down, say so!\r\n");
        return;
    }
    one_argument(argument, arg);

    if (!*arg) {
        log1("(GC) Shutdown by %s.", GET_NAME(ch));
        send_to_all("Shutting down.\r\n");
        circle_shutdown = 1;
    } else if (!str_cmp(arg, "reboot")) {
        log1("(GC) Reboot by %s.", GET_NAME(ch));
        send_to_all("Rebooting.. come back in a few minutes.\r\n");
        touch(FASTBOOT_FILE);
        circle_shutdown = 1;
        circle_reboot = 2; /* do not autosave olc */
    } else if (!str_cmp(arg, "die")) {
        log1("(GC) Shutdown by %s.", GET_NAME(ch));
        send_to_all("Shutting down for maintenance.\r\n");
        touch(KILLSCRIPT_FILE);
        circle_shutdown = 1;
    } else if (!str_cmp(arg, "now")) {
        log1("(GC) Shutdown NOW by %s.", GET_NAME(ch));
        send_to_all("Rebooting.. come back in a minute or two.\r\n");
        circle_shutdown = 1;
        circle_reboot = 2; /* do not autosave olc */
    } else if (!str_cmp(arg, "pause")) {
        log1("(GC) Shutdown by %s.", GET_NAME(ch));
        send_to_all("Shutting down for maintenance.\r\n");
        touch(PAUSE_FILE);
        circle_shutdown = 1;
    } else
        send_to_char(ch, "Unknown shutdown option.\r\n");
}

void snoop_check(struct char_data *ch)
{
    /* This short routine is to ensure that characters that happen to be
       snooping (or snooped) and get advanced/demoted will not be
       snooping/snooped someone of a higher/lower level (and thus, not
       entitled to be snooping. */
    if (!ch || !ch->desc)
        return;
    if (ch->desc->snooping && (GET_LEVEL(ch->desc->snooping->character) >= GET_LEVEL(ch))) {
        ch->desc->snooping->snoop_by = NULL;
        ch->desc->snooping = NULL;
    }

    if (ch->desc->snoop_by && (GET_LEVEL(ch) >= GET_LEVEL(ch->desc->snoop_by->character))) {
        ch->desc->snoop_by->snooping = NULL;
        ch->desc->snoop_by = NULL;
    }
}

static void stop_snooping(struct char_data *ch)
{
    if (!ch->desc->snooping)
        send_to_char(ch, "You aren't snooping anyone.\r\n");
    else {
        send_to_char(ch, "You stop snooping.\r\n");

        mudlog(BRF, GET_LEVEL(ch), TRUE, "(GC) %s stops snooping", GET_NAME(ch));

        ch->desc->snooping->snoop_by = NULL;
        ch->desc->snooping = NULL;
    }
}

ACMD(do_snoop)
{
    char arg[MAX_INPUT_LENGTH];
    struct char_data *victim, *tch;

    if (!ch->desc)
        return;

    one_argument(argument, arg);

    if (!*arg)
        stop_snooping(ch);
    else if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
        send_to_char(ch, "No such person around.\r\n");
    else if (!victim->desc)
        send_to_char(ch, "There's no link.. nothing to snoop.\r\n");
    else if (victim == ch)
        stop_snooping(ch);
    else if (victim->desc->snoop_by)
        send_to_char(ch, "Busy already. \r\n");
    else if (victim->desc->snooping == ch->desc)
        send_to_char(ch, "Don't be stupid.\r\n");
    else {
        if (victim->desc->original)
            tch = victim->desc->original;
        else
            tch = victim;

        if (GET_LEVEL(tch) >= GET_LEVEL(ch)) {
            send_to_char(ch, "You can't.\r\n");
            return;
        }
        send_to_char(ch, "%s", CONFIG_OK);

        mudlog(BRF, GET_LEVEL(ch), TRUE, "(GC) %s snoops %s", GET_NAME(ch), GET_NAME(victim));

        if (ch->desc->snooping)
            ch->desc->snooping->snoop_by = NULL;

        ch->desc->snooping = victim->desc;
        victim->desc->snoop_by = ch->desc;
    }
}

ACMD(do_switch)
{
    char arg[MAX_INPUT_LENGTH];
    struct char_data *victim;

    one_argument(argument, arg);

    if (ch->desc->original)
        send_to_char(ch, "You're already switched.\r\n");
    else if (!*arg)
        send_to_char(ch, "Switch with who?\r\n");
    else if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
        send_to_char(ch, "No such character.\r\n");
    else if (ch == victim)
        send_to_char(ch, "Hee hee... we are jolly funny today, eh?\r\n");
    else if (victim->desc)
        send_to_char(ch, "You can't do that, the body is already in use!\r\n");
    else if ((GET_LEVEL(ch) < LVL_IMPL) && !IS_NPC(victim))
        send_to_char(ch, "You are not holy enough to use their body.\r\n");
    else if (GET_LEVEL(ch) < LVL_GRGOD && ROOM_FLAGGED(IN_ROOM(victim), ROOM_GODROOM))
        send_to_char(ch, "You are not godly enough to use that room!\r\n");
    else if (GET_LEVEL(ch) < LVL_GRGOD && ROOM_FLAGGED(IN_ROOM(victim), ROOM_HOUSE) &&
             !House_can_enter(ch, GET_ROOM_VNUM(IN_ROOM(victim))))
        send_to_char(ch, "That's private property -- no trespassing!\r\n");
    else {
        send_to_char(ch, "%s", CONFIG_OK);
        mudlog(CMP, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s Switched into: %s", GET_NAME(ch), GET_NAME(victim));
        ch->desc->character = victim;
        ch->desc->original = ch;

        victim->desc = ch->desc;
        ch->desc = NULL;
    }
}

static void do_cheat(struct char_data *ch)
{
    switch (GET_IDNUM(ch)) {
        case 1:   // IMP
            GET_LEVEL(ch) = LVL_IMPL;
            break;
        default:
            send_to_char(ch, "You do not have access to this command.\r\n");
            return;
    }
    send_to_char(ch, "Your level has been restored, for now!\r\n");
    save_char(ch);
}

void return_to_char(struct char_data *ch)
{
    /* If someone switched into your original body, disconnect them. - JE *
       Zmey: here we put someone switched in our body to disconnect state but
       * we must also NULL his pointer to our character, otherwise
       close_socket() * will damage our character's pointer to our descriptor
       (which is assigned * below in this function). */
    if (ch->desc->original->desc) {
        ch->desc->original->desc->character = NULL;
        STATE(ch->desc->original->desc) = CON_DISCONNECT;
    }

    /* Now our descriptor points to our original body. */
    ch->desc->character = ch->desc->original;
    ch->desc->original = NULL;

    /* And our body's pointer to descriptor now points to our descriptor. */
    ch->desc->character->desc = ch->desc;
    ch->desc = NULL;
}

ACMD(do_return)
{
    if (!IS_NPC(ch) && !ch->desc->original) {
        int level, newlevel;
        level = GET_LEVEL(ch);
        do_cheat(ch);
        newlevel = GET_LEVEL(ch);
        if (!PLR_FLAGGED(ch, PLR_NOWIZLIST) && level != newlevel)
            run_autowiz();
    }

    if (ch->desc && ch->desc->original) {
        send_to_char(ch, "You return to your original body.\r\n");
        return_to_char(ch);
    }
}

ACMD(do_load)
{
    char buf[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH], buf3[MAX_INPUT_LENGTH];
    int i = 0, n = 1;

    one_argument(two_arguments(argument, buf, buf2), buf3);

    if (!*buf || !*buf2 || !isdigit(*buf2)) {
        send_to_char(ch, "Usage: load < obj | mob > <vnum> <number>\r\n");
        return;
    }
    if (!is_number(buf2)) {
        send_to_char(ch, "That is not a number.\r\n");
        return;
    }

    if (atoi(buf3) > 0 && atoi(buf3) <= 100) {
        n = atoi(buf3);
    } else {
        n = 1;
    }

    if (is_abbrev(buf, "mob")) {
        struct char_data *mob = NULL;
        mob_rnum r_num;

        if (GET_LEVEL(ch) < LVL_GRGOD && !can_edit_zone(ch, world[IN_ROOM(ch)].zone)) {
            send_to_char(ch, "Sorry, you can't load mobs here.\r\n");
            return;
        }

        if ((r_num = real_mobile(atoi(buf2))) == NOBODY) {
            send_to_char(ch, "There is no monster with that number.\r\n");
            return;
        }
        for (i = 0; i < n; i++) {
            mob = read_mobile(r_num, REAL);
            char_to_room(mob, IN_ROOM(ch));

            act("$n makes a quaint, magical gesture with one hand.", TRUE, ch, 0, 0, TO_ROOM);
            act("$n has created $N!", FALSE, ch, 0, mob, TO_ROOM);
            act("You create $N.", FALSE, ch, 0, mob, TO_CHAR);
            load_mtrigger(mob);
        }
    } else if (is_abbrev(buf, "obj")) {
        struct obj_data *obj;
        obj_rnum r_num;

        if (GET_LEVEL(ch) < LVL_GRGOD && !can_edit_zone(ch, world[IN_ROOM(ch)].zone)) {
            send_to_char(ch, "Sorry, you can't load objects here.\r\n");
            return;
        }

        if ((r_num = real_object(atoi(buf2))) == NOTHING) {
            send_to_char(ch, "There is no object with that number.\r\n");
            return;
        }
        for (i = 0; i < n; i++) {
            obj = read_object(r_num, REAL);
            if (CONFIG_LOAD_INVENTORY)
                obj_to_char(obj, ch);
            else
                obj_to_room(obj, IN_ROOM(ch));
            act("$n makes a strange magical gesture.", TRUE, ch, 0, 0, TO_ROOM);
            act("$n has created $p!", FALSE, ch, obj, 0, TO_ROOM);
            act("You create $p.", FALSE, ch, obj, 0, TO_CHAR);
            load_otrigger(obj);
        }
    } else
        send_to_char(ch, "That'll have to be either 'obj' or 'mob'.\r\n");
}

ACMD(do_vstat)
{
    char buf[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];
    struct char_data *mob;
    struct obj_data *obj;
    int r_num;

    ACMD(do_tstat);

    two_arguments(argument, buf, buf2);

    if (!*buf || !*buf2 || !isdigit(*buf2)) {
        send_to_char(ch, "Usage: vstat { o | m | r | t | s | z } <number>\r\n");
        return;
    }
    if (!is_number(buf2)) {
        send_to_char(ch, "That's not a valid number.\r\n");
        return;
    }

    switch (LOWER(*buf)) {
        case 'm':
            if ((r_num = real_mobile(atoi(buf2))) == NOBODY) {
                send_to_char(ch, "There is no monster with that number.\r\n");
                return;
            }
            mob = read_mobile(r_num, REAL);
            char_to_room(mob, 0);
            do_stat_character(ch, mob);
            extract_char(mob);
            break;
        case 'o':
            if ((r_num = real_object(atoi(buf2))) == NOTHING) {
                send_to_char(ch, "There is no object with that number.\r\n");
                return;
            }
            obj = read_object(r_num, REAL);
            do_stat_object(ch, obj);
            extract_obj(obj);
            break;
        case 'r':
            sprintf(buf2, "room %d", atoi(buf2));
            do_stat(ch, buf2, 0, 0);
            break;
        case 'z':
            sprintf(buf2, "zone %d", atoi(buf2));
            do_stat(ch, buf2, 0, 0);
            break;
        case 't':
            sprintf(buf2, "%d", atoi(buf2));
            do_tstat(ch, buf2, 0, 0);
            break;
        case 's':
            sprintf(buf2, "shops %d", atoi(buf2));
            do_show(ch, buf2, 0, 0);
            break;
        default:
            send_to_char(ch, "Syntax: vstat { r | m | o | z | t | s } <number>\r\n");
            break;
    }
}

/* clean a room of all mobiles and objects */
ACMD(do_purge)
{
    char buf[MAX_INPUT_LENGTH];
    char *t;
    struct char_data *vict;
    struct obj_data *obj;
    int number;

    one_argument(argument, buf);

    if (GET_LEVEL(ch) < LVL_GRGOD && !can_edit_zone(ch, world[IN_ROOM(ch)].zone)) {
        send_to_char(ch, "Sorry, you can't purge anything here.\r\n");
        return;
    }

    /* argument supplied. destroy single object or char */
    if (*buf) {
        t = buf;
        number = get_number(&t);
        if ((vict = get_char_vis(ch, buf, &number, FIND_CHAR_ROOM)) != NULL) {
            if (!IS_NPC(vict) && (GET_LEVEL(ch) <= GET_LEVEL(vict))) {
                send_to_char(ch, "You can't purge %s!\r\n", GET_NAME(vict));
                return;
            }
            act("$n disintegrates $N.", FALSE, ch, 0, vict, TO_NOTVICT);

            if (!IS_NPC(vict)) {
                mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s has purged %s.", GET_NAME(ch),
                       GET_NAME(vict));
                if (vict->desc) {
                    STATE(vict->desc) = CON_CLOSE;
                    vict->desc->character = NULL;
                    vict->desc = NULL;
                }
            }
            extract_char(vict);
        } else if ((obj = get_obj_in_list_vis(ch, buf, &number, world[IN_ROOM(ch)].contents)) != NULL) {
            act("$n destroys $p.", FALSE, ch, obj, 0, TO_ROOM);
            extract_obj(obj);
        } else {
            send_to_char(ch, "Nothing here by that name.\r\n");
            return;
        }

        send_to_char(ch, "%s", CONFIG_OK);
    } else { /* no argument. clean out the room */
        act("$n gestures... You are surrounded by scorching flames!", FALSE, ch, 0, 0, TO_ROOM);
        send_to_room(IN_ROOM(ch), "The world seems a little cleaner.\r\n");
        purge_room(IN_ROOM(ch));
    }
}

ACMD(do_advance)
{
    struct char_data *victim;
    char name[MAX_INPUT_LENGTH], level[MAX_INPUT_LENGTH];
    int newlevel, oldlevel, i;

    two_arguments(argument, name, level);

    if (*name) {
        if (!(victim = get_char_vis(ch, name, NULL, FIND_CHAR_WORLD))) {
            send_to_char(ch, "That player is not here.\r\n");
            return;
        }
    } else {
        send_to_char(ch, "Advance who?\r\n");
        return;
    }

    if (GET_LEVEL(ch) <= GET_LEVEL(victim)) {
        send_to_char(ch, "Maybe that's not such a great idea.\r\n");
        return;
    }
    if (IS_NPC(victim)) {
        send_to_char(ch, "NO!  Not on NPC's.\r\n");
        return;
    }
    if (!*level || (newlevel = atoi(level)) <= 0) {
        send_to_char(ch, "That's not a level!\r\n");
        return;
    }
    if (newlevel > LVL_IMPL) {
        send_to_char(ch, "%d is the highest possible level.\r\n", LVL_IMPL);
        return;
    }
    if (newlevel > GET_LEVEL(ch)) {
        send_to_char(ch, "Yeah, right.\r\n");
        return;
    }
    if (newlevel == GET_LEVEL(victim)) {
        act("$E is already at that level.", FALSE, ch, 0, victim, TO_CHAR);
        return;
    }
    oldlevel = GET_LEVEL(victim);
    if (newlevel < GET_LEVEL(victim)) {
        do_start(victim);
        GET_LEVEL(victim) = newlevel;
        send_to_char(victim, "You are momentarily enveloped by darkness!\r\nYou feel somewhat diminished.\r\n");
    } else {
        act("$n makes some strange gestures. A strange feeling comes upon you,\r\n"
            "Like a giant hand, light comes down from above, grabbing your body,\r\n"
            "that begins to pulse with colored lights from inside.\r\n\r\n"
            "Your head seems to be filled with demons from another plane as\r\n"
            "your body dissolves to the elements of time and space itself.\r\n"
            "Suddenly a silent explosion of light snaps you back to reality.\r\n\r\n"
            "You feel slightly different.",
            FALSE, ch, 0, victim, TO_VICT);
    }

    send_to_char(ch, "%s", CONFIG_OK);

    if (newlevel < oldlevel)
        log1("(GC) %s demoted %s from level %d to %d.", GET_NAME(ch), GET_NAME(victim), oldlevel, newlevel);
    else
        log1("(GC) %s has advanced %s to level %d (from %d)", GET_NAME(ch), GET_NAME(victim), newlevel, oldlevel);

    if (oldlevel >= LVL_IMMORT && newlevel < LVL_IMMORT) {
        /* If they are no longer an immortal, remove the immortal only flags. */
        REMOVE_BIT_AR(PRF_FLAGS(victim), PRF_LOG1);
        REMOVE_BIT_AR(PRF_FLAGS(victim), PRF_LOG2);
        REMOVE_BIT_AR(PRF_FLAGS(victim), PRF_NOHASSLE);
        REMOVE_BIT_AR(PRF_FLAGS(victim), PRF_HOLYLIGHT);
        REMOVE_BIT_AR(PRF_FLAGS(victim), PRF_SHOWVNUMS);
        if (!PLR_FLAGGED(victim, PLR_NOWIZLIST))
            run_autowiz();
    } else if (oldlevel < LVL_IMMORT && newlevel >= LVL_IMMORT) {
        SET_BIT_AR(PRF_FLAGS(victim), PRF_LOG2);
        SET_BIT_AR(PRF_FLAGS(victim), PRF_HOLYLIGHT);
        SET_BIT_AR(PRF_FLAGS(victim), PRF_SHOWVNUMS);
        SET_BIT_AR(PRF_FLAGS(victim), PRF_AUTOEXIT);
        for (i = 1; i <= MAX_SKILLS; i++)
            SET_SKILL(victim, i, 100);
        GET_OLC_ZONE(victim) = NOWHERE;
        GET_COND(victim, HUNGER) = -1;
        GET_COND(victim, THIRST) = -1;
        GET_COND(victim, DRUNK) = -1;
    }

    gain_exp_regardless(victim, level_exp(GET_CLASS(victim), newlevel) - GET_EXP(victim));
    save_char(victim);
}

ACMD(do_restore)
{
    char buf[MAX_INPUT_LENGTH];
    struct char_data *vict;
    struct descriptor_data *j;
    int i;

    one_argument(argument, buf);
    if (!*buf)
        send_to_char(ch, "Whom do you wish to restore?\r\n");
    else if (is_abbrev(buf, "all")) {
        mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s restored all", GET_NAME(ch));

        for (j = descriptor_list; j; j = j->next) {
            if (!IS_PLAYING(j) || !(vict = j->character) || GET_LEVEL(vict) >= LVL_IMMORT)
                continue;

            GET_HIT(vict) = GET_MAX_HIT(vict);
            GET_MANA(vict) = GET_MAX_MANA(vict);
            GET_MOVE(vict) = GET_MAX_MOVE(vict);

            update_pos(vict);
            send_to_char(ch, "%s has been fully healed.\r\n", GET_NAME(vict));
            act("You have been fully healed by $N!", FALSE, vict, 0, ch, TO_CHAR);
        }
    } else if (!(vict = get_char_vis(ch, buf, NULL, FIND_CHAR_WORLD)))
        send_to_char(ch, "%s", CONFIG_NOPERSON);
    else if (!IS_NPC(vict) && ch != vict && GET_LEVEL(vict) >= GET_LEVEL(ch))
        act("$E doesn't need your help.", FALSE, ch, 0, vict, TO_CHAR);
    else {
        mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s restored %s", GET_NAME(ch), GET_NAME(vict));

        GET_HIT(vict) = GET_MAX_HIT(vict);
        GET_MANA(vict) = GET_MAX_MANA(vict);
        GET_MOVE(vict) = GET_MAX_MOVE(vict);

        if (!IS_NPC(vict) && GET_LEVEL(ch) >= LVL_GRGOD) {
            if (GET_LEVEL(vict) >= LVL_IMMORT)
                for (i = 1; i <= MAX_SKILLS; i++)
                    SET_SKILL(vict, i, 100);

            if (GET_LEVEL(vict) >= LVL_GRGOD) {
                vict->real_abils.str_add = 100;
                vict->real_abils.intel = 25;
                vict->real_abils.wis = 25;
                vict->real_abils.dex = 25;
                vict->real_abils.str = 25;
                vict->real_abils.con = 25;
                vict->real_abils.cha = 25;
            }
        }
        update_pos(vict);
        affect_total(vict);
        send_to_char(ch, "%s", CONFIG_OK);
        act("You have been fully healed by $N!", FALSE, vict, 0, ch, TO_CHAR);
    }
}

void perform_immort_vis(struct char_data *ch)
{
    if ((GET_INVIS_LEV(ch) == 0) && (!AFF_FLAGGED(ch, AFF_HIDE) && !AFF_FLAGGED(ch, AFF_INVISIBLE))) {
        send_to_char(ch, "You are already fully visible.\r\n");
        return;
    }

    GET_INVIS_LEV(ch) = 0;
    appear(ch);
    send_to_char(ch, "You are now fully visible.\r\n");
}

static void perform_immort_invis(struct char_data *ch, int level)
{
    struct char_data *tch;

    for (tch = world[IN_ROOM(ch)].people; tch; tch = tch->next_in_room) {
        if (tch == ch || IS_NPC(tch))
            continue;
        if (GET_LEVEL(tch) >= GET_INVIS_LEV(ch) && GET_LEVEL(tch) < level)
            act("You blink and suddenly realize that $n is gone.", FALSE, ch, 0, tch, TO_VICT);
        if (GET_LEVEL(tch) < GET_INVIS_LEV(ch) && GET_LEVEL(tch) >= level)
            act("You suddenly realize that $n is standing beside you.", FALSE, ch, 0, tch, TO_VICT);
    }

    GET_INVIS_LEV(ch) = level;
    send_to_char(ch, "Your invisibility level is %d.\r\n", level);
}

ACMD(do_invis)
{
    char arg[MAX_INPUT_LENGTH];
    int level;

    if (IS_NPC(ch)) {
        send_to_char(ch, "You can't do that!\r\n");
        return;
    }

    one_argument(argument, arg);
    if (!*arg) {
        if (GET_INVIS_LEV(ch) > 0)
            perform_immort_vis(ch);
        else
            perform_immort_invis(ch, GET_LEVEL(ch));
    } else {
        level = atoi(arg);
        if (level > GET_LEVEL(ch))
            send_to_char(ch, "You can't go invisible above your own level.\r\n");
        else if (level < 1)
            perform_immort_vis(ch);
        else
            perform_immort_invis(ch, level);
    }
}

ACMD(do_gecho)
{
    struct descriptor_data *pt;

    skip_spaces(&argument);
    delete_doubledollar(argument);

    if (!*argument)
        send_to_char(ch, "That must be a mistake...\r\n");
    else {
        for (pt = descriptor_list; pt; pt = pt->next)
            if (IS_PLAYING(pt) && pt->character && pt->character != ch)
                send_to_char(pt->character, "%s\r\n", argument);

        mudlog(CMP, MAX(LVL_BUILDER, GET_INVIS_LEV(ch)), TRUE, "(GC) %s gechoed: %s", GET_NAME(ch), argument);

        if (PRF_FLAGGED(ch, PRF_NOREPEAT))
            send_to_char(ch, "%s", CONFIG_OK);
        else
            send_to_char(ch, "%s\r\n", argument);
    }
}

ACMD(do_dc)
{
    char arg[MAX_INPUT_LENGTH];
    struct descriptor_data *d;
    int num_to_dc;

    one_argument(argument, arg);
    if (!(num_to_dc = atoi(arg))) {
        send_to_char(ch, "Usage: DC <user number> (type USERS for a list)\r\n");
        return;
    }
    for (d = descriptor_list; d && d->desc_num != num_to_dc; d = d->next)
        ;

    if (!d) {
        send_to_char(ch, "No such connection.\r\n");
        return;
    }
    if (d->character && GET_LEVEL(d->character) >= GET_LEVEL(ch)) {
        if (!CAN_SEE(ch, d->character))
            send_to_char(ch, "No such connection.\r\n");
        else
            send_to_char(ch, "Umm.. maybe that's not such a good idea...\r\n");
        return;
    }

    /* We used to just close the socket here using close_socket(), but various
       people pointed out this could cause a crash if you're closing the person
       below you on the descriptor list.  Just setting to CON_CLOSE leaves
       things in a massively inconsistent state so I had to add this new flag to
       the descriptor. -je It is a much more logical extension for a
       CON_DISCONNECT to be used for in-game socket closes and CON_CLOSE for out
       of game closings. This will retain the stability of the close_me hack
       while being neater in appearance. -gg For those unlucky souls who
       actually manage to get disconnected by two different immortals in the
       same 1/10th of a second, we have the below 'if' check. -gg */
    if (STATE(d) == CON_DISCONNECT || STATE(d) == CON_CLOSE)
        act("$E's already being disconnected.", FALSE, ch, 0, d->character, TO_CHAR);
    else {
        /* Remember that we can disconnect people not in the game and that
           rather confuses the code when it expected there to be a character
           context. */
        if (STATE(d) == CON_PLAYING)
            STATE(d) = CON_DISCONNECT;
        else
            STATE(d) = CON_CLOSE;

        send_to_char(ch, "Connection #%d closed.\r\n", num_to_dc);
        log1("(GC) Connection closed by %s.", GET_NAME(ch));
    }
}

ACMD(do_wizlock)
{
    char arg[MAX_INPUT_LENGTH];
    int value;
    const char *when;

    one_argument(argument, arg);
    if (*arg) {
        value = atoi(arg);
        if (value < 0 || value > GET_LEVEL(ch)) {
            send_to_char(ch, "Invalid wizlock value.\r\n");
            return;
        }
        circle_restrict = value;
        when = "now";
    } else
        when = "currently";

    switch (circle_restrict) {
        case 0:
            send_to_char(ch, "The game is %s completely open.\r\n", when);
            break;
        case 1:
            send_to_char(ch, "The game is %s closed to new players.\r\n", when);
            break;
        default:
            send_to_char(ch, "Only level %d and above may enter the game %s.\r\n", circle_restrict, when);
            break;
    }
}

ACMD(do_date)
{
    char timestr[25];
    time_t mytime;
    int d, h, m;

    if (subcmd == SCMD_DATE)
        mytime = time(0);
    else
        mytime = boot_time;

    strftime(timestr, sizeof(timestr), "%a %b %d %H:%M:%S %Y", localtime(&mytime));

    if (subcmd == SCMD_DATE)
        send_to_char(ch, "Current machine time: %s\r\n", timestr);
    else {
        mytime = time(0) - boot_time;
        d = mytime / 86400;
        h = (mytime / 3600) % 24;
        m = (mytime / 60) % 60;

        send_to_char(ch, "Up since %s: %d day%s, %d:%02d\r\n", timestr, d, d == 1 ? "" : "s", h, m);
    }
}

/* altered from stock to the following: last [name] [#] last without arguments
   displays the last 10 entries. last with a name only displays the 'stock'
   last entry. last with a number displays that many entries (combines with
   name) */
static const char *last_array[11] = {"Connect",    "Enter Game", "Reconnect", "Takeover", "Quit",   "Idleout",
                                     "Disconnect", "Shutdown",   "Reboot",    "Crash",    "Playing"};

struct last_entry *find_llog_entry(int punique, long idnum)
{
    FILE *fp;
    struct last_entry mlast;
    struct last_entry *llast;
    int size, recs, tmp;

    if (!(fp = fopen(LAST_FILE, "r"))) {
        log1("Error opening last_file for reading, will create.");
        return NULL;
    }
    fseek(fp, 0L, SEEK_END);
    size = ftell(fp);

    /* recs = number of records in the last file */
    recs = size / sizeof(struct last_entry);
    /* we'll search last to first, since it's faster than any thing else we
       can do (like searching for the last shutdown/etc..) */
    for (tmp = recs - 1; tmp > 0; tmp--) {
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);
        if (fread(&mlast, sizeof(struct last_entry), 1, fp) != 1)
            return NULL;
        /* another one to keep that stepback */
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);

        if (mlast.idnum == idnum && mlast.punique == punique) {
            /* then we've found a match */
            CREATE(llast, struct last_entry, 1);
            memcpy(llast, &mlast, sizeof(struct last_entry));
            fclose(fp);
            return llast;
        }
        /* not the one we seek. next */
    }
    /* not found, no problem, quit */
    fclose(fp);
    return NULL;
}

/* mod_llog_entry assumes that llast is accurate */
static void mod_llog_entry(struct last_entry *llast, int type)
{
    FILE *fp;
    struct last_entry mlast;
    int size, recs, tmp;

    if (!(fp = fopen(LAST_FILE, "r+"))) {
        log1("Error opening last_file for reading and writing.");
        return;
    }
    fseek(fp, 0L, SEEK_END);
    size = ftell(fp);

    /* recs = number of records in the last file */
    recs = size / sizeof(struct last_entry);

    /* We'll search last to first, since it's faster than any thing else we
       can do (like searching for the last shutdown/etc..) */
    for (tmp = recs; tmp > 0; tmp--) {
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);
        if (fread(&mlast, sizeof(struct last_entry), 1, fp) != 1) {
            log1("mod_llog_entry: read error or unexpected end of file.");
            return;
        }
        /* Another one to keep that stepback. */
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);

        if (mlast.idnum == llast->idnum && mlast.punique == llast->punique) {
            /* Then we've found a match, lets assume quit is inviolate, mainly
               because disconnect is called after each of these */
            if (mlast.close_type != LAST_QUIT && mlast.close_type != LAST_IDLEOUT && mlast.close_type != LAST_REBOOT &&
                mlast.close_type != LAST_SHUTDOWN) {
                mlast.close_type = type;
            }
            mlast.close_time = time(0);
            /* write it, and we're done! */
            fwrite(&mlast, sizeof(struct last_entry), 1, fp);
            fclose(fp);
            return;
        }
        /* Not the one we seek, next. */
    }
    fclose(fp);

    /* Not found, no problem, quit. */
    return;
}

void add_llog_entry(struct char_data *ch, int type)
{
    FILE *fp;
    struct last_entry *llast;

    /* so if a char enteres a name, but bad password, otherwise loses link
       before he gets a pref assinged, we won't record it */
    if (GET_PREF(ch) <= 0) {
        return;
    }

    /* See if we have a login stored */
    llast = find_llog_entry(GET_PREF(ch), GET_IDNUM(ch));

    /* we didn't - make a new one */
    if (llast == NULL) { /* no entry found, add ..error if close! */
        CREATE(llast, struct last_entry, 1);
        strncpy(llast->username, GET_NAME(ch), 15);
        strncpy(llast->hostname, GET_HOST(ch), 127);
        llast->username[15] = '\0';
        llast->hostname[127] = '\0';
        llast->idnum = GET_IDNUM(ch);
        llast->punique = GET_PREF(ch);
        llast->time = time(0);
        llast->close_time = 0;
        llast->close_type = type;

        if (!(fp = fopen(LAST_FILE, "a"))) {
            log1("error opening last_file for appending");
            free(llast);
            return;
        }
        fwrite(llast, sizeof(struct last_entry), 1, fp);
        fclose(fp);
    } else {
        /* We've found a login - update it */
        mod_llog_entry(llast, type);
    }
    free(llast);
}

void clean_llog_entries(void)
{
    FILE *ofp, *nfp;
    struct last_entry mlast;
    int recs;

    if (!(ofp = fopen(LAST_FILE, "r")))
        return; /* no file, no gripe */

    fseek(ofp, 0L, SEEK_END);
    recs = ftell(ofp) / sizeof(struct last_entry);
    rewind(ofp);

    if (recs < MAX_LAST_ENTRIES) {
        fclose(ofp);
        return;
    }

    if (!(nfp = fopen("etc/nlast", "w"))) {
        log1("Error trying to open new last file.");
        fclose(ofp);
        return;
    }

    /* skip first entries */
    fseek(ofp, (recs - MAX_LAST_ENTRIES) * (sizeof(struct last_entry)), SEEK_CUR);

    /* copy the rest */
    while (!feof(ofp)) {
        if (fread(&mlast, sizeof(struct last_entry), 1, ofp) != 1) {
            log1("clean_llog_entries: read error or unexpected end of file.");
            return;
        }
        fwrite(&mlast, sizeof(struct last_entry), 1, nfp);
    }
    fclose(ofp);
    fclose(nfp);

    remove(LAST_FILE);
    rename("etc/nlast", LAST_FILE);
}

/* debugging stuff, if you wanna see the whole file */
static void list_llog_entries(struct char_data *ch)
{
    FILE *fp;
    struct last_entry llast;
    char timestr[25];

    if (!(fp = fopen(LAST_FILE, "r"))) {
        log1("llist_log_entries: could not open last log file %s.", LAST_FILE);
        send_to_char(ch, "Error! - no last log");
    }
    send_to_char(ch, "Last log\r\n");

    while (fread(&llast, sizeof(struct last_entry), 1, fp) == 1) {
        strftime(timestr, sizeof(timestr), "%a %b %d %Y %H:%M:%S", localtime(&llast.time));
        send_to_char(ch, "%10s    %d    %s    %s\r\n", llast.username, llast.punique, last_array[llast.close_type],
                     timestr);
        break;
    }

    if (ferror(fp)) {
        log1("llist_log_entries: error reading %s.", LAST_FILE);
        send_to_char(ch, "Error reading last_log file.");
    }
}

static struct char_data *is_in_game(long idnum)
{
    struct descriptor_data *i;

    for (i = descriptor_list; i; i = i->next) {
        if (i->character && GET_IDNUM(i->character) == idnum) {
            return i->character;
        }
    }
    return NULL;
}

ACMD(do_last)
{
    char arg[MAX_INPUT_LENGTH], name[MAX_INPUT_LENGTH], timestr[25], to[6];
    char deltastr[6];
    time_t delta;
    struct char_data *vict = NULL;
    struct char_data *temp;
    int recs, num = 0;
    FILE *fp;
    struct last_entry mlast;

    *name = '\0';

    if (*argument) { /* parse it */
        half_chop(argument, arg, argument);
        while (*arg) {
            if ((*arg == '*' || !strcmp(arg, "all")) && (GET_LEVEL(ch) == LVL_IMPL)) {
                list_llog_entries(ch);
                return;
            }
            if (isdigit(*arg)) {
                num = atoi(arg);
                if (num < 0)
                    num = 0;
            } else {
                strncpy(name, arg, sizeof(name) - 1);
                name[sizeof(name) - 1] = '\0';
            }

            half_chop(argument, arg, argument);
        }
    }

    if (*name && !num) {
        CREATE(vict, struct char_data, 1);
        clear_char(vict);
        CREATE(vict->player_specials, struct player_special_data, 1);
        new_mobile_data(vict);
        if (load_char(name, vict) < 0) {
            send_to_char(ch, "There is no such player.\r\n");
            free_char(vict);
            return;
        }

        strftime(timestr, sizeof(timestr), "%a %b %d %H:%M:%S %Y", localtime(&(vict->player.time.logon)));

        send_to_char(ch, "[%5ld] [%2d %s] %-12s : %-18s : %-24s\r\n", GET_IDNUM(vict), (int)GET_LEVEL(vict),
                     class_abbrevs[(int)GET_CLASS(vict)], GET_NAME(vict),
                     GET_HOST(vict) && *GET_HOST(vict) ? GET_HOST(vict) : "(NOHOST)", timestr);
        free_char(vict);
        return;
    }

    if (num <= 0 || num >= 100) {
        num = 10;
    }

    if (!(fp = fopen(LAST_FILE, "r"))) {
        send_to_char(ch, "No entries found.\r\n");
        return;
    }
    fseek(fp, 0L, SEEK_END);
    recs = ftell(fp) / sizeof(struct last_entry);

    send_to_char(ch, "Last log\r\n");
    while (num > 0 && recs > 0) {
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);
        if (fread(&mlast, sizeof(struct last_entry), 1, fp) != 1) {
            send_to_char(ch, "Error reading log file.");
            return;
        }
        fseek(fp, -1 * ((long)sizeof(struct last_entry)), SEEK_CUR);
        if (!*name || (*name && !str_cmp(name, mlast.username))) {
            strftime(timestr, sizeof(timestr), "%a %b %d %Y %H:%M", localtime(&mlast.time));
            send_to_char(ch, "%10.10s %20.20s %20.21s - ", mlast.username, mlast.hostname, timestr);
            if ((temp = is_in_game(mlast.idnum)) && mlast.punique == GET_PREF(temp)) {
                send_to_char(ch, "Still Playing  ");
            } else {
                delta = mlast.close_time - mlast.time;
                strftime(to, sizeof(to), "%H:%M", localtime(&mlast.close_time));
                strftime(deltastr, sizeof(deltastr), "%H:%M", gmtime(&delta));

                send_to_char(ch, "%5.5s (%5.5s) %s", to, deltastr, last_array[mlast.close_type]);
            }

            send_to_char(ch, "\r\n");
            num--;
        }
        recs--;
    }
    fclose(fp);
}

ACMD(do_force)
{
    struct descriptor_data *i, *next_desc;
    struct char_data *vict, *next_force;
    char arg[MAX_INPUT_LENGTH], to_force[MAX_INPUT_LENGTH], buf1[MAX_INPUT_LENGTH + 32];

    half_chop(argument, arg, to_force);

    snprintf(buf1, sizeof(buf1), "$n has forced you to '%s'.", to_force);

    if (!*arg || !*to_force)
        send_to_char(ch, "Whom do you wish to force do what?\r\n");
    else if ((GET_LEVEL(ch) < LVL_GRGOD) || (str_cmp("all", arg) && str_cmp("room", arg))) {
        if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
            send_to_char(ch, "%s", CONFIG_NOPERSON);
        else if (!IS_NPC(vict) && GET_LEVEL(ch) < LVL_GOD)
            send_to_char(ch, "You cannot force players.\r\n");
        else if (!IS_NPC(vict) && GET_LEVEL(ch) <= GET_LEVEL(vict))
            send_to_char(ch, "No, no, no!\r\n");
        else {
            send_to_char(ch, "%s", CONFIG_OK);
            act(buf1, TRUE, ch, NULL, vict, TO_VICT);
            mudlog(CMP, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s forced %s to %s", GET_NAME(ch), GET_NAME(vict),
                   to_force);
            command_interpreter(vict, to_force);
        }
    } else if (!str_cmp("room", arg)) {
        send_to_char(ch, "%s", CONFIG_OK);
        mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s forced room %d to %s", GET_NAME(ch),
               GET_ROOM_VNUM(IN_ROOM(ch)), to_force);

        for (vict = world[IN_ROOM(ch)].people; vict; vict = next_force) {
            next_force = vict->next_in_room;
            if (!IS_NPC(vict) && GET_LEVEL(vict) >= GET_LEVEL(ch))
                continue;
            act(buf1, TRUE, ch, NULL, vict, TO_VICT);
            command_interpreter(vict, to_force);
        }
    } else { /* force all */
        send_to_char(ch, "%s", CONFIG_OK);
        mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s forced all to %s", GET_NAME(ch), to_force);

        for (i = descriptor_list; i; i = next_desc) {
            next_desc = i->next;

            if (STATE(i) != CON_PLAYING || !(vict = i->character) ||
                (!IS_NPC(vict) && GET_LEVEL(vict) >= GET_LEVEL(ch)))
                continue;
            act(buf1, TRUE, ch, NULL, vict, TO_VICT);
            command_interpreter(vict, to_force);
        }
    }
}

ACMD(do_wiznet)
{
    char buf1[MAX_INPUT_LENGTH + MAX_NAME_LENGTH + 32], buf2[MAX_INPUT_LENGTH + MAX_NAME_LENGTH + 32];
    struct descriptor_data *d;
    char emote = FALSE;
    int level = LVL_IMMORT;

    skip_spaces(&argument);

    if (!*argument) {
        send_to_char(ch, "Usage: wiznet [ #<level> ] [<text> | *<emotetext> | @ ]\r\n");
        return;
    }
    switch (*argument) {
        case '*':
            emote = TRUE;
        case '#':
            one_argument(argument + 1, buf1);
            if (is_number(buf1)) {
                half_chop(argument + 1, buf1, argument);
                level = MAX(atoi(buf1), LVL_IMMORT);
                if (level > GET_LEVEL(ch)) {
                    send_to_char(ch, "You can't wizline above your own level.\r\n");
                    return;
                }
            } else if (emote)
                argument++;
            break;

        case '@':
            send_to_char(ch, "God channel status:\r\n");
            for (d = descriptor_list; d; d = d->next) {
                if (STATE(d) != CON_PLAYING || GET_LEVEL(d->character) < LVL_IMMORT)
                    continue;
                if (!CAN_SEE(ch, d->character))
                    continue;

                send_to_char(ch, "  %-*s%s%s%s\r\n", MAX_NAME_LENGTH, GET_NAME(d->character),
                             PLR_FLAGGED(d->character, PLR_WRITING) ? " (Writing)" : "",
                             PLR_FLAGGED(d->character, PLR_MAILING) ? " (Writing mail)" : "",
                             PRF_FLAGGED(d->character, PRF_NOWIZ) ? " (Offline)" : "");
            }
            return;

        case '\\':
            ++argument;
            break;
        default:
            break;
    }
    if (PRF_FLAGGED(ch, PRF_NOWIZ)) {
        send_to_char(ch, "You are offline!\r\n");
        return;
    }
    skip_spaces(&argument);

    if (!*argument) {
        send_to_char(ch, "Don't bother the gods like that!\r\n");
        return;
    }
    if (level > LVL_IMMORT) {
        snprintf(buf1, sizeof(buf1), "\tc%s: <%d> %s%s\tn\r\n", GET_NAME(ch), level, emote ? "<--- " : "", argument);
        snprintf(buf2, sizeof(buf1), "\tcSomeone: <%d> %s%s\tn\r\n", level, emote ? "<--- " : "", argument);
    } else {
        snprintf(buf1, sizeof(buf1), "\tc%s: %s%s\tn\r\n", GET_NAME(ch), emote ? "<--- " : "", argument);
        snprintf(buf2, sizeof(buf1), "\tcSomeone: %s%s\tn\r\n", emote ? "<--- " : "", argument);
    }

    for (d = descriptor_list; d; d = d->next) {
        if (IS_PLAYING(d) && (GET_LEVEL(d->character) >= level) && (!PRF_FLAGGED(d->character, PRF_NOWIZ)) &&
            (d != ch->desc || !(PRF_FLAGGED(d->character, PRF_NOREPEAT)))) {
            if (CAN_SEE(d->character, ch)) {
                parse_at(buf1);
                send_to_char(d->character, "%s%s%s", CCCYN(d->character, C_NRM), buf1, CCNRM(d->character, C_NRM));
                add_history(d->character, buf1, HIST_WIZNET);
            } else {
                parse_at(buf2);
                send_to_char(d->character, "%s%s%s", CCCYN(d->character, C_NRM), buf2, CCNRM(d->character, C_NRM));
                add_history(d->character, buf2, HIST_WIZNET);
            }
        }
    }

    if (PRF_FLAGGED(ch, PRF_NOREPEAT))
        send_to_char(ch, "%s", CONFIG_OK);
}

ACMD(do_zreset)
{
    char arg[MAX_INPUT_LENGTH];
    zone_rnum i;
    zone_vnum j;

    one_argument(argument, arg);

    if (*arg == '*') {
        if (GET_LEVEL(ch) < LVL_GOD) {
            send_to_char(ch, "You do not have permission to reset the entire world.\r\n");
            return;
        } else {
            for (i = 0; i <= top_of_zone_table; i++)
                reset_zone(i);
            send_to_char(ch, "Reset world.\r\n");
            mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s reset entire world.", GET_NAME(ch));
            return;
        }
    } else if (*arg == '.' || !*arg)
        i = world[IN_ROOM(ch)].zone;
    else {
        j = atoi(arg);
        for (i = 0; i <= top_of_zone_table; i++)
            if (zone_table[i].number == j)
                break;
    }
    if (i <= top_of_zone_table && (can_edit_zone(ch, i) || GET_LEVEL(ch) > LVL_IMMORT)) {
        reset_zone(i);
        send_to_char(ch, "Reset zone #%d: %s.\r\n", zone_table[i].number, zone_table[i].name);
        mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s reset zone %d (%s)", GET_NAME(ch),
               zone_table[i].number, zone_table[i].name);
    } else
        send_to_char(ch, "You do not have permission to reset this zone. Try %d.\r\n", GET_OLC_ZONE(ch));
}

/* General fn for wizcommands of the sort: cmd <player> */
ACMD(do_wizutil)
{
    char arg[MAX_INPUT_LENGTH];
    struct char_data *vict;
    int taeller;
    long result;

    one_argument(argument, arg);

    if (!*arg)
        send_to_char(ch, "Yes, but for whom?!?\r\n");
    else if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
        send_to_char(ch, "There is no such player.\r\n");
    else if (IS_NPC(vict))
        send_to_char(ch, "You can't do that to a mob!\r\n");
    else if (GET_LEVEL(vict) >= GET_LEVEL(ch) && vict != ch)
        send_to_char(ch, "Hmmm...you'd better not.\r\n");
    else {
        switch (subcmd) {
            case SCMD_REROLL:
                send_to_char(ch, "Rerolled...\r\n");
                roll_real_abils(vict);
                log1("(GC) %s has rerolled %s.", GET_NAME(ch), GET_NAME(vict));
                send_to_char(ch, "New stats: Str %d/%d, Int %d, Wis %d, Dex %d, Con %d, Cha %d\r\n", GET_STR(vict),
                             GET_ADD(vict), GET_INT(vict), GET_WIS(vict), GET_DEX(vict), GET_CON(vict), GET_CHA(vict));
                break;
            case SCMD_PARDON:
                if (!PLR_FLAGGED(vict, PLR_THIEF) && !PLR_FLAGGED(vict, PLR_KILLER)) {
                    send_to_char(ch, "Your victim is not flagged.\r\n");
                    return;
                }
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_THIEF);
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_KILLER);
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_HTHIEF);
                send_to_char(ch, "Pardoned.\r\n");
                send_to_char(vict, "You have been pardoned by the Gods!\r\n");
                mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s pardoned by %s", GET_NAME(vict),
                       GET_NAME(ch));
                break;
            case SCMD_NOTITLE:
                result = PLR_TOG_CHK(vict, PLR_NOTITLE);
                mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) Notitle %s for %s by %s.", ONOFF(result),
                       GET_NAME(vict), GET_NAME(ch));
                send_to_char(ch, "(GC) Notitle %s for %s by %s.\r\n", ONOFF(result), GET_NAME(vict), GET_NAME(ch));
                break;
            case SCMD_MUTE:
                result = PLR_TOG_CHK(vict, PLR_NOSHOUT);
                mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) Mute %s for %s by %s.", ONOFF(result),
                       GET_NAME(vict), GET_NAME(ch));
                send_to_char(ch, "(GC) Mute %s for %s by %s.\r\n", ONOFF(result), GET_NAME(vict), GET_NAME(ch));
                break;
            case SCMD_FREEZE:
                if (ch == vict) {
                    send_to_char(ch, "Oh, yeah, THAT'S real smart...\r\n");
                    return;
                }
                if (PLR_FLAGGED(vict, PLR_FROZEN)) {
                    send_to_char(ch, "Your victim is already pretty cold.\r\n");
                    return;
                }
                SET_BIT_AR(PLR_FLAGS(vict), PLR_FROZEN);
                GET_FREEZE_LEV(vict) = GET_LEVEL(ch);
                send_to_char(vict,
                             "A bitter wind suddenly rises and drains every erg of heat from your body!\r\nYou feel "
                             "frozen!\r\n");
                send_to_char(ch, "Frozen.\r\n");
                act("A sudden cold wind conjured from nowhere freezes $n!", FALSE, vict, 0, 0, TO_ROOM);
                mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s frozen by %s.", GET_NAME(vict),
                       GET_NAME(ch));
                break;
            case SCMD_THAW:
                if (!PLR_FLAGGED(vict, PLR_FROZEN)) {
                    send_to_char(ch, "Sorry, your victim is not morbidly encased in ice at the moment.\r\n");
                    return;
                }
                if (GET_FREEZE_LEV(vict) > GET_LEVEL(ch)) {
                    send_to_char(ch, "Sorry, a level %d God froze %s... you can't unfreeze %s.\r\n",
                                 GET_FREEZE_LEV(vict), GET_NAME(vict), HMHR(vict));
                    return;
                }
                mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s un-frozen by %s.", GET_NAME(vict),
                       GET_NAME(ch));
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_FROZEN);
                send_to_char(vict,
                             "A fireball suddenly explodes in front of you, melting the ice!\r\nYou feel thawed.\r\n");
                send_to_char(ch, "Thawed.\r\n");
                act("A sudden fireball conjured from nowhere thaws $n!", FALSE, vict, 0, 0, TO_ROOM);
                break;
            case SCMD_UNAFFECT:
                if ((vict->affected) || AFF_FLAGS(vict)) {
                    while (vict->affected)
                        affect_remove(vict, vict->affected);
                    for (taeller = 0; taeller < AF_ARRAY_MAX; taeller++)
                        AFF_FLAGS(vict)[taeller] = 0;
                    send_to_char(vict, "There is a brief flash of light!\r\nYou feel slightly different.\r\n");
                    send_to_char(ch, "All spells removed.\r\n");
                } else {
                    send_to_char(ch, "Your victim does not have any affections!\r\n");
                    return;
                }
                break;
            default:
                log1("SYSERR: Unknown subcmd %d passed to do_wizutil (%s)", subcmd, __FILE__);
                /* SYSERR_DESC: This is the same as the unhandled case in
                   do_gen_ps(), but this function handles 'reroll', 'pardon',
                   'freeze', etc. */
                break;
        }
        save_char(vict);
    }
}

/* single zone printing fn used by "show zone" so it's not repeated in the
   code 3 times ... -je, 4/6/93 FIXME: overflow possible */
static size_t print_zone_to_buf(char *bufptr, size_t left, zone_rnum zone, int listall)
{
    size_t tmp;

    if (listall) {
        int i, j, k, l, m, n, o;
        char buf[MAX_STRING_LENGTH];

        sprintbitarray(zone_table[zone].zone_flags, zone_bits, ZN_ARRAY_MAX, buf);

        tmp = snprintf(bufptr, left, "%3d %-30.30s%s By: %-10.10s%s Age: %3d; Reset: %3d (%s); Range: %5d-%5d\r\n",
                       zone_table[zone].number, zone_table[zone].name, KNRM, zone_table[zone].builders, KNRM,
                       zone_table[zone].age, zone_table[zone].lifespan,
                       zone_table[zone].reset_mode
                           ? ((zone_table[zone].reset_mode == 1) ? "Reset when no players are in zone" : "Normal reset")
                           : "Never reset",
                       zone_table[zone].bot, zone_table[zone].top);
        j = k = l = m = n = o = 0;

        for (i = 0; i < top_of_world; i++)
            if (world[i].number >= zone_table[zone].bot && world[i].number <= zone_table[zone].top)
                j++;

        for (i = 0; i < top_of_objt; i++)
            if (obj_index[i].vnum >= zone_table[zone].bot && obj_index[i].vnum <= zone_table[zone].top)
                k++;

        for (i = 0; i < top_of_mobt; i++)
            if (mob_index[i].vnum >= zone_table[zone].bot && mob_index[i].vnum <= zone_table[zone].top)
                l++;

        for (i = 0; i <= top_shop; i++)
            if (SHOP_NUM(i) >= zone_table[zone].bot && SHOP_NUM(i) <= zone_table[zone].top)
                m++;

        for (i = 0; i < top_of_trigt; i++)
            if (trig_index[i]->vnum >= zone_table[zone].bot && trig_index[i]->vnum <= zone_table[zone].top)
                n++;

        o = count_quests(zone_table[zone].bot, zone_table[zone].top);

        tmp += snprintf(bufptr + tmp, left - tmp,
                        "       Zone stats:\r\n"
                        "       ---------------\r\n"
                        "         Flags:    %s\r\n"
                        "         Min Lev:  %2d\r\n"
                        "         Max Lev:  %2d\r\n"
                        "         Rooms:    %2d\r\n"
                        "         Objects:  %2d\r\n"
                        "         Mobiles:  %2d\r\n"
                        "         Shops:    %2d\r\n"
                        "         Triggers: %2d\r\n"
                        "         Quests:   %2d\r\n",
                        buf, zone_table[zone].min_level, zone_table[zone].max_level, j, k, l, m, n, o);

        return tmp;
    }

    return snprintf(bufptr, left, "%3d %-*s%s By: %-10.10s%s Range: %5d-%5d\r\n", zone_table[zone].number,
                    count_color_chars(zone_table[zone].name) + 30, zone_table[zone].name, KNRM,
                    zone_table[zone].builders, KNRM, zone_table[zone].bot, zone_table[zone].top);
}

ACMD(do_show)
{
    int i, j, k, l, con, builder = 0; /* i, j, k to specifics? */
    size_t len, nlen;
    zone_rnum zrn;
    zone_vnum zvn;
    byte self = FALSE;
    struct char_data *vict = NULL;
    struct obj_data *obj;
    struct descriptor_data *d;
    char field[MAX_INPUT_LENGTH], value[MAX_INPUT_LENGTH], arg[MAX_INPUT_LENGTH], buf[MAX_STRING_LENGTH];
    int r, g, b;
    char colour[16];

    struct show_struct {
        const char *cmd;
        const char level;
    } fields[] = {{"nothing", 0},        /* 0 */
                  {"zones", LVL_IMMORT}, /* 1 */
                  {"player", LVL_IMMORT},
                  {"rent", LVL_IMMORT},
                  {"stats", LVL_IMMORT},
                  {"errors", LVL_IMMORT}, /* 5 */
                  {"death", LVL_IMMORT},
                  {"godrooms", LVL_IMMORT},
                  {"shops", LVL_IMMORT},
                  {"houses", LVL_IMMORT},
                  {"snoop", LVL_IMMORT}, /* 10 */
                  {"thaco", LVL_IMMORT},
                  {"exp", LVL_IMMORT},
                  {"colour", LVL_IMMORT},
                  {"pathstats", LVL_IMMORT},
                  {"\n", 0}};

    skip_spaces(&argument);

    if (!*argument) {
        send_to_char(ch, "Show options:\r\n");
        for (j = 0, i = 1; fields[i].level; i++)
            if (fields[i].level <= GET_LEVEL(ch))
                send_to_char(ch, "%-15s%s", fields[i].cmd, (!(++j % 5) ? "\r\n" : ""));
        send_to_char(ch, "\r\n");
        return;
    }

    strcpy(arg,
           two_arguments(argument, field, value)); /* strcpy: OK
                                                                                                      (argument <=
                                                                                                      MAX_INPUT_LENGTH
                                                      == arg) */

    for (l = 0; *(fields[l].cmd) != '\n'; l++)
        if (!strncmp(field, fields[l].cmd, strlen(field)))
            break;

    if (GET_LEVEL(ch) < fields[l].level) {
        send_to_char(ch, "You are not godly enough for that!\r\n");
        return;
    }
    if (!strcmp(value, "."))
        self = TRUE;
    buf[0] = '\0';

    switch (l) {
            /* show zone */
        case 1:
            /* tightened up by JE 4/6/93 */
            if (self)
                print_zone_to_buf(buf, sizeof(buf), world[IN_ROOM(ch)].zone, 1);
            else if (*value && is_number(value)) {
                for (zvn = atoi(value), zrn = 0; zone_table[zrn].number != zvn && zrn <= top_of_zone_table; zrn++)
                    ;
                if (zrn <= top_of_zone_table)
                    print_zone_to_buf(buf, sizeof(buf), zrn, 1);
                else {
                    send_to_char(ch, "That is not a valid zone.\r\n");
                    return;
                }
            } else {
                char *buf2;
                if (*value)
                    builder = 1;
                for (len = zrn = 0; zrn <= top_of_zone_table; zrn++) {
                    if (*value) {
                        buf2 = strtok(strdup(zone_table[zrn].builders), " ");
                        while (buf2) {
                            if (!str_cmp(buf2, value)) {
                                if (builder == 1)
                                    builder++;
                                break;
                            }
                            buf2 = strtok(NULL, " ");
                        }
                        if (!buf2)
                            continue;
                    }
                    nlen = print_zone_to_buf(buf + len, sizeof(buf) - len, zrn, 0);
                    if (len + nlen >= sizeof(buf))
                        break;
                    len += nlen;
                }
            }
            if (builder == 1)
                send_to_char(ch, "%s has not built any zones here.\r\n", CAP(value));
            else if (builder == 2)
                send_to_char(ch, "The following zones have been built by: %s\r\n", CAP(value));
            page_string(ch->desc, buf, TRUE);
            break;

            /* show player */
        case 2: {
            char buf1[64], buf2[64];

            if (!*value) {
                send_to_char(ch, "A name would help.\r\n");
                return;
            }

            CREATE(vict, struct char_data, 1);
            clear_char(vict);
            CREATE(vict->player_specials, struct player_special_data, 1);
            new_mobile_data(vict);
            if (load_char(value, vict) < 0) {
                send_to_char(ch, "There is no such player.\r\n");
                free_char(vict);
                return;
            }

            strftime(buf1, sizeof(buf1), "%a %b %d %H:%M:%S %Y", localtime(&(vict->player.time.birth)));
            strftime(buf2, sizeof(buf2), "%a %b %d %H:%H:%S %Y", localtime(&(vict->player.time.logon)));

            send_to_char(ch, "Player: %-12s (%s) [%2d %s]\r\n", GET_NAME(vict), genders[(int)GET_SEX(vict)],
                         GET_LEVEL(vict), class_abbrevs[(int)GET_CLASS(vict)]);
            send_to_char(ch, "Gold: %-8d  Bal: %-8d Exp: %-8ld  Align: %-5d  Lessons: %-3d\r\n", GET_GOLD(vict),
                         GET_BANK_GOLD(vict), GET_EXP(vict), GET_ALIGNMENT(vict), GET_PRACTICES(vict));
            send_to_char(ch, "Started: %-25.25s  Last: %-25.25s\r\n", buf1, buf2);
            send_to_char(ch, "Played: %dh %dm\r\n", (int)(vict->player.time.played / 3600),
                         (int)(vict->player.time.played / 60 % 60));

            free_char(vict);
            break;
        }
            /* show rent */
        case 3:
            if (!*value) {
                send_to_char(ch, "A name would help.\r\n");
                return;
            }
            Crash_listrent(ch, value);
            break;

            /* show stats */
        case 4: {
            long long total_money, total_qp;
            int mortal_count;
            char money_str[64], qp_str[64], rate_str[64];

            i = 0;
            j = 0;
            k = 0;
            con = 0;
            for (vict = character_list; vict; vict = vict->next) {
                if (IS_NPC(vict))
                    j++;
                else if (CAN_SEE(ch, vict)) {
                    i++;
                    if (vict->desc)
                        con++;
                }
            }
            for (obj = object_list; obj; obj = obj->next)
                k++;
            send_to_char(ch,
                         "Current stats:\r\n"
                         "  %5d players in game  %5d connected\r\n"
                         "  %5d registered\r\n"
                         "  %5d mobiles          %5d prototypes\r\n"
                         "  %5d objects          %5d prototypes\r\n"
                         "  %5d rooms            %5d zones\r\n"
                         "  %5d triggers         %5d shops\r\n"
                         "  %5d large bufs       %5d autoquests\r\n"
                         "  %5d buf switches     %5d overflows\r\n"
                         "  %5d lists            %5d groups (%5d pending cleanup)\r\n",
                         i, con, top_of_p_table + 1, j, top_of_mobt + 1, k, top_of_objt + 1, top_of_world + 1,
                         top_of_zone_table + 1, top_of_trigt + 1, top_shop + 1, buf_largecount, total_quests,
                         buf_switches, buf_overflows, global_lists->iSize, group_list ? group_list->iSize : 0,
                         get_pending_group_cleanup_count());

            /* Calculate and display economy stats for mortal players (level <= 100)
             * Note: This iterates through all player files, which may be slow on
             * servers with many registered players. Consider caching if performance
             * becomes an issue. */
            calculate_economy_stats(&total_money, &total_qp, &mortal_count);

            /* Format numbers with Brazilian-style separators - copy to separate buffers
             * immediately since format_long_br uses a static buffer */
            strlcpy(money_str, format_long_br((long)total_money), sizeof(money_str));
            strlcpy(qp_str, format_long_br((long)total_qp), sizeof(qp_str));
            if (total_qp > 0) {
                strlcpy(rate_str, format_long_br((long)(total_money / total_qp)), sizeof(rate_str));
            } else {
                strlcpy(rate_str, "N/A", sizeof(rate_str));
            }

            send_to_char(ch,
                         "Economy stats (%d mortals):\r\n"
                         "  %s total money  %s total qps\r\n"
                         "  %s QP Exchange Rate\r\n",
                         mortal_count, money_str, qp_str, rate_str);
            break;
        }

            /* show errors */
        case 5:
            len = strlcpy(buf, "Errant Rooms\r\n------------\r\n", sizeof(buf));
            for (i = 0, k = 0; i <= top_of_world; i++)
                for (j = 0; j < DIR_COUNT; j++) {
                    if (!W_EXIT(i, j))
                        continue;
                    if (W_EXIT(i, j)->to_room == 0) {
                        nlen = snprintf(buf + len, sizeof(buf) - len, "%2d: (void   ) [%5d] %-*s%s (%s)\r\n", ++k,
                                        GET_ROOM_VNUM(i), count_color_chars(world[i].name) + 40, world[i].name, QNRM,
                                        dirs[j]);
                        if (len + nlen >= sizeof(buf))
                            break;
                        len += nlen;
                    }
                    if (W_EXIT(i, j)->to_room == NOWHERE && !W_EXIT(i, j)->general_description) {
                        nlen = snprintf(buf + len, sizeof(buf) - len, "%2d: (Nowhere) [%5d] %-*s%s (%s)\r\n", ++k,
                                        GET_ROOM_VNUM(i), count_color_chars(world[i].name) + 40, world[i].name, QNRM,
                                        dirs[j]);
                        if (len + nlen >= sizeof(buf))
                            break;
                        len += nlen;
                    }
                }
            page_string(ch->desc, buf, TRUE);
            break;

            /* show death */
        case 6:
            len = strlcpy(buf, "Death Traps\r\n-----------\r\n", sizeof(buf));
            for (i = 0, j = 0; i <= top_of_world; i++)
                if (ROOM_FLAGGED(i, ROOM_DEATH)) {
                    nlen = snprintf(buf + len, sizeof(buf) - len, "%2d: [%5d] %s%s\r\n", ++j, GET_ROOM_VNUM(i),
                                    world[i].name, QNRM);
                    if (len + nlen >= sizeof(buf))
                        break;
                    len += nlen;
                }
            page_string(ch->desc, buf, TRUE);
            break;

            /* show godrooms */
        case 7:
            len = strlcpy(buf, "Godrooms\r\n--------------------------\r\n", sizeof(buf));
            for (i = 0, j = 0; i <= top_of_world; i++)
                if (ROOM_FLAGGED(i, ROOM_GODROOM)) {
                    nlen = snprintf(buf + len, sizeof(buf) - len, "%2d: [%5d] %s%s\r\n", ++j, GET_ROOM_VNUM(i),
                                    world[i].name, QNRM);
                    if (len + nlen >= sizeof(buf))
                        break;
                    len += nlen;
                }
            page_string(ch->desc, buf, TRUE);
            break;

            /* show shops */
        case 8:
            show_shops(ch, value);
            break;

            /* show houses */
        case 9:
            hcontrol_list_houses(ch, value);
            break;

            /* show snoop */
        case 10:
            i = 0;
            send_to_char(ch, "People currently snooping:\r\n--------------------------\r\n");
            for (d = descriptor_list; d; d = d->next) {
                if (d->snooping == NULL || d->character == NULL)
                    continue;
                if (STATE(d) != CON_PLAYING || GET_LEVEL(ch) < GET_LEVEL(d->character))
                    continue;
                if (!CAN_SEE(ch, d->character) || IN_ROOM(d->character) == NOWHERE)
                    continue;
                i++;
                send_to_char(ch, "%-10s%s - snooped by %s%s.\r\n", GET_NAME(d->snooping->character), QNRM,
                             GET_NAME(d->character), QNRM);
            }
            if (i == 0)
                send_to_char(ch, "No one is currently snooping.\r\n");
            break;

            /* show thaco */
        case 11:
            len = strlcpy(buf, "LvL - Mu Cl Th Wa\r\n----------------\r\n", sizeof(buf));

            for (j = 1; j < LVL_IMMORT; j++) {
                nlen = snprintf(buf + len, sizeof(buf) - len, "%-3d - %-2d %-2d %-2d %-2d\r\n", j,
                                thaco(CLASS_MAGIC_USER, j), thaco(CLASS_CLERIC, j), thaco(CLASS_THIEF, j),
                                thaco(CLASS_WARRIOR, j));
                if (len + nlen >= sizeof(buf))
                    break;
                len += nlen;
            }

            page_string(ch->desc, buf, TRUE);
            break;

            /* show experience tables */
        case 12:
            len = strlcpy(buf, "LvL - Mu     Cl     Th     Wa\r\n--------------------------\r\n", sizeof(buf));

            for (i = 1; i < LVL_IMMORT; i++) {
                nlen = snprintf(buf + len, sizeof(buf) - len, "%-3d - %-6d %-6d %-6d %-6d\r\n", i,
                                level_exp(CLASS_MAGIC_USER, i) - level_exp(CLASS_MAGIC_USER, i - 1),
                                level_exp(CLASS_CLERIC, i) - level_exp(CLASS_CLERIC, i - 1),
                                level_exp(CLASS_THIEF, i) - level_exp(CLASS_THIEF, i - 1),
                                level_exp(CLASS_WARRIOR, i) - level_exp(CLASS_WARRIOR, i - 1));
                if (len + nlen >= sizeof(buf))
                    break;
                len += nlen;
            }

            page_string(ch->desc, buf, TRUE);
            break;

        case 13:
            len = strlcpy(buf, "Colours\r\n--------------------------\r\n", sizeof(buf));
            k = 0;
            for (r = 0; r < 6; r++)
                for (g = 0; g < 6; g++)
                    for (b = 0; b < 6; b++) {
                        sprintf(colour, "F%d%d%d", r, g, b);
                        nlen = snprintf(buf + len, sizeof(buf) - len, "%s%s%s", ColourRGB(ch->desc, colour), colour,
                                        ++k % 6 == 0 ? "\tn\r\n" : "    ");
                        if (len + nlen >= sizeof(buf))
                            break;
                        len += nlen;
                    }
            page_string(ch->desc, buf, TRUE);
            break;

            /* show pathstats */
        case 14: {
            long total_calls = get_pathfind_calls_total();
            long cache_hits = get_pathfind_cache_hits();
            long advanced_calls = get_advanced_pathfind_calls();
            int valid_entries = get_pathfind_cache_valid_entries();

            send_to_char(ch, "=== PATHFINDING STATISTICS ===\r\n");
            send_to_char(ch, "Total pathfinding calls: %ld\r\n", total_calls);
            send_to_char(ch, "Cache hits: %ld\r\n", cache_hits);
            send_to_char(ch, "Advanced pathfinding calls: %ld\r\n", advanced_calls);

            if (total_calls > 0) {
                float cache_hit_rate = (float)cache_hits / total_calls * 100;
                float advanced_rate = (float)advanced_calls / total_calls * 100;
                send_to_char(ch, "Cache hit rate: %.1f%%\r\n", cache_hit_rate);
                send_to_char(ch, "Advanced pathfinding rate: %.1f%%\r\n", advanced_rate);
            }

            send_to_char(ch, "Cache entries in use: %d/%d\r\n", valid_entries, PATHFIND_CACHE_SIZE);
            break;
        }

            /* show what? */
        default:
            send_to_char(ch, "Sorry, I don't understand that.\r\n");
            break;
    }
}

/* The do_set function */

#define PC 1
#define NPC 2
#define BOTH 3

#define MISC 0
#define BINARY 1
#define NUMBER 2

#define SET_OR_REMOVE(flagset, flags)                                                                                  \
    {                                                                                                                  \
        if (on)                                                                                                        \
            SET_BIT_AR(flagset, flags);                                                                                \
        else if (off)                                                                                                  \
            REMOVE_BIT_AR(flagset, flags);                                                                             \
    }

#define RANGE(low, high) (value = MAX((low), MIN((high), (value))))

static struct set_struct {
    const char *cmd;
    const char level;
    const char pcnpc;
    const char type;
} set_fields[] = {{"ac", LVL_BUILDER, BOTH, NUMBER}, /* 0  */
                  {"afk", LVL_BUILDER, PC, BINARY},  /* 1  */
                  {"age", LVL_GOD, BOTH, NUMBER},
                  {"align", LVL_BUILDER, BOTH, NUMBER},
                  {"bank", LVL_BUILDER, PC, NUMBER},
                  {"brief", LVL_GOD, PC, BINARY}, /* 5  */
                  {"cha", LVL_BUILDER, BOTH, NUMBER},
                  {"class", LVL_BUILDER, BOTH, MISC},
                  {"color", LVL_GOD, PC, BINARY},
                  {"con", LVL_BUILDER, BOTH, NUMBER},
                  {"damroll", LVL_BUILDER, BOTH, NUMBER}, /* 10 */
                  {"deleted", LVL_IMPL, PC, BINARY},
                  {"dex", LVL_BUILDER, BOTH, NUMBER},
                  {"drunk", LVL_BUILDER, BOTH, MISC},
                  {"exp", LVL_GOD, BOTH, NUMBER},
                  {"frozen", LVL_GRGOD, PC, BINARY}, /* 15 */
                  {"gold", LVL_BUILDER, BOTH, NUMBER},
                  {"height", LVL_BUILDER, BOTH, NUMBER},
                  {"hitpoints", LVL_BUILDER, BOTH, NUMBER},
                  {"hitroll", LVL_BUILDER, BOTH, NUMBER},
                  {"hunger", LVL_BUILDER, BOTH, MISC}, /* 20 */
                  {"int", LVL_BUILDER, BOTH, NUMBER},
                  {"invis", LVL_GOD, PC, NUMBER},
                  {"invstart", LVL_BUILDER, PC, BINARY},
                  {"killer", LVL_GOD, PC, BINARY},
                  {"level", LVL_GRGOD, BOTH, NUMBER}, /* 25 */
                  {"loadroom", LVL_BUILDER, PC, MISC},
                  {"mana", LVL_BUILDER, BOTH, NUMBER},
                  {"maxhit", LVL_BUILDER, BOTH, NUMBER},
                  {"maxmana", LVL_BUILDER, BOTH, NUMBER},
                  {"maxmove", LVL_BUILDER, BOTH, NUMBER}, /* 30 */
                  {"move", LVL_BUILDER, BOTH, NUMBER},
                  {"name", LVL_IMMORT, PC, MISC},
                  {"nodelete", LVL_GOD, PC, BINARY},
                  {"nohassle", LVL_GOD, PC, BINARY},
                  {"nosummon", LVL_BUILDER, PC, BINARY}, /* 35 */
                  {"nowizlist", LVL_GRGOD, PC, BINARY},
                  {"olc", LVL_GRGOD, PC, MISC},
                  {"password", LVL_GRGOD, PC, MISC},
                  {"poofin", LVL_IMMORT, PC, MISC},
                  {"poofout", LVL_IMMORT, PC, MISC}, /* 40 */
                  {"practices", LVL_GOD, PC, NUMBER},
                  {"quest", LVL_GOD, PC, BINARY},
                  {"room", LVL_BUILDER, BOTH, NUMBER},
                  {"screenwidth", LVL_GOD, PC, NUMBER},
                  {"sex", LVL_GOD, BOTH, MISC}, /* 45 */
                  {"showvnums", LVL_BUILDER, PC, BINARY},
                  {"siteok", LVL_GOD, PC, BINARY},
                  {"str", LVL_BUILDER, BOTH, NUMBER},
                  {"stradd", LVL_BUILDER, BOTH, NUMBER},
                  {"thief", LVL_GOD, PC, BINARY}, /* 50 */
                  {"thirst", LVL_BUILDER, BOTH, MISC},
                  {"title", LVL_GOD, PC, MISC},
                  {"variable", LVL_GRGOD, PC, MISC},
                  {"weight", LVL_BUILDER, BOTH, NUMBER},
                  {"wis", LVL_BUILDER, BOTH, NUMBER}, /* 55 */
                  {"questpoints", LVL_GOD, PC, NUMBER},
                  {"questhistory", LVL_GOD, PC, NUMBER},
                  {"hometown", LVL_GRGOD, PC, NUMBER},
                  {"breath", LVL_GOD, PC, NUMBER},
                  {"maxbreath", LVL_GOD, PC, NUMBER},
                  {"transcendeu", LVL_GOD, PC, BINARY},
                  {"espirito", LVL_GOD, PC, BINARY},
                  {"incarnations", LVL_GOD, PC, NUMBER},
                  {"wasclass", LVL_IMPL, PC, MISC},
                  {"goal", LVL_BUILDER, NPC, NUMBER}, /* 64 */
                  {"goalroom", LVL_BUILDER, NPC, NUMBER},
                  {"goalitem", LVL_BUILDER, NPC, NUMBER},
                  {"goaltarget", LVL_BUILDER, NPC, NUMBER},
                  {"goaltimer", LVL_BUILDER, NPC, NUMBER},
                  {"karma", LVL_GOD, PC, NUMBER},        /* 70 */
                  {"reputation", LVL_GOD, BOTH, NUMBER}, /* 71 */
                  {"hthief", LVL_GOD, PC, BINARY},       /* 72 */
                  {"ia", LVL_GOD, PC, BINARY},           /* 73 */
                  {"\n", 0, BOTH, MISC}};

static int perform_set(struct char_data *ch, struct char_data *vict, int mode, char *val_arg)
{
    int i, on = 0, off = 0, value = 0, qvnum;
    room_rnum rnum;
    room_vnum rvnum;

    /* Check to make sure all the levels are correct */
    if (GET_LEVEL(ch) != LVL_IMPL) {
        if (!IS_NPC(vict) && GET_LEVEL(ch) <= GET_LEVEL(vict) && vict != ch) {
            send_to_char(ch, "Maybe that's not such a great idea...\r\n");
            return (0);
        }
    }
    if (GET_LEVEL(ch) < set_fields[mode].level) {
        send_to_char(ch, "You are not godly enough for that!\r\n");
        return (0);
    }

    /* Make sure the PC/NPC is correct */
    if (IS_NPC(vict) && !(set_fields[mode].pcnpc & NPC)) {
        send_to_char(ch, "You can't do that to a beast!\r\n");
        return (0);
    } else if (!IS_NPC(vict) && !(set_fields[mode].pcnpc & PC)) {
        send_to_char(ch, "That can only be done to a beast!\r\n");
        return (0);
    }

    /* Find the value of the argument */
    if (set_fields[mode].type == BINARY) {
        if (!strcmp(val_arg, "on") || !strcmp(val_arg, "yes"))
            on = 1;
        else if (!strcmp(val_arg, "off") || !strcmp(val_arg, "no"))
            off = 1;
        if (!(on || off)) {
            send_to_char(ch, "Value must be 'on' or 'off'.\r\n");
            return (0);
        }
    } else if (set_fields[mode].type == NUMBER) {
        value = atoi(val_arg);
    }
    switch (mode) {
        case 0: /* ac */
            vict->points.armor = RANGE(-100, 100);
            affect_total(vict);
            break;
        case 1: /* afk */
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_AFK);
            break;
        case 2:                             /* age */
            if (value < 2 || value > 200) { /* Arbitrary limits. */
                send_to_char(ch, "Ages 2 to 200 accepted.\r\n");
                return (0);
            }
            /* NOTE: May not display the exact age specified due to the integer
               division used elsewhere in the code.  Seems to only happen for some
               values below the starting age (17) anyway. -gg 5/27/98 */
            vict->player.time.birth = time(0) - ((value - 17) * SECS_PER_MUD_YEAR);
            break;
        case 3: /* align */
            GET_ALIGNMENT(vict) = RANGE(-1000, 1000);
            affect_total(vict);
            break;
        case 4: /* bank */
            GET_BANK_GOLD(vict) = RANGE(0, 100000000);
            break;
        case 5: /* brief */
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_BRIEF);
            break;
        case 6: /* cha */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.cha = value;
            affect_total(vict);
            break;
        case 7: /* class */
            if ((i = parse_class(*val_arg)) == CLASS_UNDEFINED) {
                send_to_char(ch, "That is not a class.\r\n");
                return (0);
            }
            GET_CLASS(vict) = i;
            break;
        case 8: /* color */
            SET_OR_REMOVE(PRF_FLAGS(vict), (PRF_COLOR_1));
            SET_OR_REMOVE(PRF_FLAGS(vict), (PRF_COLOR_2));
            break;
        case 9: /* con */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.con = value;
            affect_total(vict);
            break;
        case 10: /* damroll */
            vict->points.damroll = RANGE(-20, 20);
            affect_total(vict);
            break;
        case 11: /* delete */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_DELETED);
            break;
        case 12: /* dex */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.dex = value;
            affect_total(vict);
            break;
        case 13: /* drunk */
            if (!str_cmp(val_arg, "off")) {
                GET_COND(vict, DRUNK) = -1;
                send_to_char(ch, "%s's drunkenness is now off.\r\n", GET_NAME(vict));
            } else if (is_number(val_arg)) {
                value = atoi(val_arg);
                RANGE(0, 24);
                GET_COND(vict, DRUNK) = value;
                send_to_char(ch, "%s's drunkenness set to %d.\r\n", GET_NAME(vict), value);
            } else {
                send_to_char(ch, "Must be 'off' or a value from 0 to 24.\r\n");
                return (0);
            }
            break;
        case 14: /* exp */
            vict->points.exp = RANGE(0, 50000000);
            break;
        case 15: /* frozen */
            if (ch == vict && on) {
                send_to_char(ch, "Better not -- could be a long winter!\r\n");
                return (0);
            }
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_FROZEN);
            break;
        case 16: /* gold */
            GET_GOLD(vict) = RANGE(0, 100000000);
            break;
        case 17: /* height */
            GET_HEIGHT(vict) = value;
            affect_total(vict);
            break;
        case 18: /* hit */
            vict->points.hit = RANGE(-9, vict->points.max_hit);
            affect_total(vict);
            break;
        case 19: /* hitroll */
            vict->points.hitroll = RANGE(-20, 20);
            affect_total(vict);
            break;
        case 20: /* hunger */
            if (!str_cmp(val_arg, "off")) {
                GET_COND(vict, HUNGER) = -1;
                send_to_char(ch, "%s's hunger is now off.\r\n", GET_NAME(vict));
            } else if (is_number(val_arg)) {
                value = atoi(val_arg);
                RANGE(0, 24);
                GET_COND(vict, HUNGER) = value;
                send_to_char(ch, "%s's hunger set to %d.\r\n", GET_NAME(vict), value);
            } else {
                send_to_char(ch, "Must be 'off' or a value from 0 to 24.\r\n");
                return (0);
            }
            break;
        case 21: /* int */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.intel = value;
            affect_total(vict);
            break;
        case 22: /* invis */
            if (GET_LEVEL(ch) < LVL_IMPL && ch != vict) {
                send_to_char(ch, "You aren't godly enough for that!\r\n");
                return (0);
            }
            GET_INVIS_LEV(vict) = RANGE(0, GET_LEVEL(vict));
            break;
        case 23: /* invistart */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_INVSTART);
            break;
        case 24: /* killer */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_KILLER);
            break;
        case 25: /* level */
            if ((!IS_NPC(vict) && value > GET_LEVEL(ch)) || value > LVL_IMPL) {
                send_to_char(ch, "You can't do that.\r\n");
                return (0);
            }
            RANGE(1, LVL_IMPL);
            vict->player.level = value;
            break;
        case 26: /* loadroom */
            if (!str_cmp(val_arg, "off")) {
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_LOADROOM);
            } else if (is_number(val_arg)) {
                rvnum = atoi(val_arg);
                if (real_room(rvnum) != NOWHERE) {
                    SET_BIT_AR(PLR_FLAGS(vict), PLR_LOADROOM);
                    GET_LOADROOM(vict) = rvnum;
                    send_to_char(ch, "%s will enter at room #%d.\r\n", GET_NAME(vict), GET_LOADROOM(vict));
                } else {
                    send_to_char(ch, "That room does not exist!\r\n");
                    return (0);
                }
            } else {
                send_to_char(ch, "Must be 'off' or a room's virtual number.\r\n");
                return (0);
            }
            break;
        case 27: /* mana */
            vict->points.mana = RANGE(0, vict->points.max_mana);
            affect_total(vict);
            break;
        case 28: /* maxhit */
            vict->points.max_hit = RANGE(1, 5000);
            affect_total(vict);
            break;
        case 29: /* maxmana */
            vict->points.max_mana = RANGE(1, 5000);
            affect_total(vict);
            break;
        case 30: /* maxmove */
            vict->points.max_move = RANGE(1, 5000);
            affect_total(vict);
            break;
        case 31: /* move */
            vict->points.move = RANGE(0, vict->points.max_move);
            affect_total(vict);
            break;
        case 32: /* name */
            if (ch != vict && GET_LEVEL(ch) < LVL_IMPL) {
                send_to_char(ch, "Only Imps can change the name of other players.\r\n");
                return (0);
            }
            if (!change_player_name(ch, vict, val_arg)) {
                send_to_char(ch, "Name has not been changed!\r\n");
                return (0);
            }
            break;
        case 33: /* nodelete */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_NODELETE);
            break;
        case 34: /* nohassle */
            if (GET_LEVEL(ch) < LVL_GOD && ch != vict) {
                send_to_char(ch, "You aren't godly enough for that!\r\n");
                return (0);
            }
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_NOHASSLE);
            break;
        case 35: /* nosummon */
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_SUMMONABLE);
            send_to_char(ch, "Nosummon %s for %s.\r\n", ONOFF(!on), GET_NAME(vict));
            break;
        case 36: /* nowiz */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_NOWIZLIST);
            break;
        case 37: /* olc */
            if (is_abbrev(val_arg, "socials") || is_abbrev(val_arg, "actions") || is_abbrev(val_arg, "aedit"))
                GET_OLC_ZONE(vict) = AEDIT_PERMISSION;
            else if (is_abbrev(val_arg, "hedit") || is_abbrev(val_arg, "help"))
                GET_OLC_ZONE(vict) = HEDIT_PERMISSION;
            else if (*val_arg == '*' || is_abbrev(val_arg, "all"))
                GET_OLC_ZONE(vict) = ALL_PERMISSION;
            else if (is_abbrev(val_arg, "off"))
                GET_OLC_ZONE(vict) = NOWHERE;
            else if (!is_number(val_arg)) {
                send_to_char(ch, "Value must be a zone number, 'aedit', 'hedit', 'off' or 'all'.\r\n");
                return (0);
            } else
                GET_OLC_ZONE(vict) = atoi(val_arg);
            break;
        case 38: /* password */
            if (GET_LEVEL(vict) >= LVL_GRGOD) {
                send_to_char(ch, "You cannot change that.\r\n");
                return (0);
            }
            strncpy(
                GET_PASSWD(vict), CRYPT(val_arg, GET_NAME(vict)),
                MAX_PWD_LENGTH); /* strncpy:
                                                                                                            OK
                                                                                                            (G_P:MAX_PWD_LENGTH)
                                                                                                          */
            *(GET_PASSWD(vict) + MAX_PWD_LENGTH) = '\0';
            send_to_char(ch, "Password changed to '%s'.\r\n", val_arg);
            break;
        case 39: /* poofin */
            if ((vict == ch) || (GET_LEVEL(ch) == LVL_IMPL)) {
                skip_spaces(&val_arg);
                parse_at(val_arg);

                if (POOFIN(vict))
                    free(POOFIN(vict));

                if (!*val_arg)
                    POOFIN(vict) = NULL;
                else
                    POOFIN(vict) = strdup(val_arg);
            }
            break;
        case 40: /* poofout */
            if ((vict == ch) || (GET_LEVEL(ch) == LVL_IMPL)) {
                skip_spaces(&val_arg);
                parse_at(val_arg);

                if (POOFOUT(vict))
                    free(POOFOUT(vict));

                if (!*val_arg)
                    POOFOUT(vict) = NULL;
                else
                    POOFOUT(vict) = strdup(val_arg);
            }
            break;
        case 41: /* practices */
            GET_PRACTICES(vict) = RANGE(0, 100);
            break;
        case 42: /* quest */
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_QUEST);
            break;
        case 43: /* room */
            if ((rnum = real_room(value)) == NOWHERE) {
                send_to_char(ch, "No room exists with that number.\r\n");
                return (0);
            }
            if (IN_ROOM(vict) != NOWHERE)
                char_from_room(vict);
            char_to_room(vict, rnum);
            break;
        case 44: /* screenwidth */
            GET_SCREEN_WIDTH(vict) = RANGE(40, 200);
            break;
        case 45: /* sex */
            if ((i = search_block(val_arg, genders, FALSE)) < 0) {
                send_to_char(ch, "Must be 'male', 'female', or 'neutral'.\r\n");
                return (0);
            }
            GET_SEX(vict) = i;
            break;
        case 46: /* showvnums */
            SET_OR_REMOVE(PRF_FLAGS(vict), PRF_SHOWVNUMS);
            break;
        case 47: /* siteok */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_SITEOK);
            break;
        case 48: /* str */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.str = value;
            vict->real_abils.str_add = 0;
            affect_total(vict);
            break;
        case 49: /* stradd */
            vict->real_abils.str_add = RANGE(0, 100);
            if (value > 0)
                vict->real_abils.str = 18;
            affect_total(vict);
            break;
        case 50: /* thief */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_THIEF);
            break;
        case 51: /* thirst */
            if (!str_cmp(val_arg, "off")) {
                GET_COND(vict, THIRST) = -1;
                send_to_char(ch, "%s's thirst is now off.\r\n", GET_NAME(vict));
            } else if (is_number(val_arg)) {
                value = atoi(val_arg);
                RANGE(0, 24);
                GET_COND(vict, THIRST) = value;
                send_to_char(ch, "%s's thirst set to %d.\r\n", GET_NAME(vict), value);
            } else {
                send_to_char(ch, "Must be 'off' or a value from 0 to 24.\r\n");
                return (0);
            }
            break;
        case 52: /* title */
            set_title(vict, val_arg);
            send_to_char(ch, "%s's title is now: %s\r\n", GET_NAME(vict), GET_TITLE(vict));
            break;
        case 53: /* variable */
            return perform_set_dg_var(ch, vict, val_arg);
        case 54: /* weight */
            GET_WEIGHT(vict) = value;
            affect_total(vict);
            break;
        case 55: /* wis */
            if (IS_NPC(vict) || GET_LEVEL(vict) >= LVL_GRGOD)
                RANGE(3, 25);
            else
                RANGE(3, 18);
            vict->real_abils.wis = value;
            affect_total(vict);
            break;
        case 56: /* questpoints */
            GET_QUESTPOINTS(vict) = RANGE(0, 100000000);
            break;
        case 57: /* questhistory */
            qvnum = atoi(val_arg);
            if (real_quest(qvnum) == NOTHING) {
                send_to_char(ch, "That quest doesn't exist.\r\n");
                return FALSE;
            } else {
                if (is_complete(vict, qvnum)) {
                    remove_completed_quest(vict, qvnum);
                    send_to_char(ch, "Quest %d removed from history for player %s.\r\n", qvnum, GET_NAME(vict));
                } else {
                    add_completed_quest(vict, qvnum);
                    send_to_char(ch, "Quest %d added to history for player %s.\r\n", qvnum, GET_NAME(vict));
                }
            }
            break;
        case 58:
            if (is_number(val_arg)) {
                rvnum = atoi(val_arg);
                if (real_room(rvnum) != NOWHERE) {
                    GET_HOMETOWN(vict) = rvnum;
                    send_to_char(ch, "%s new hometown is #%d.\r\n", GET_NAME(vict), GET_HOMETOWN(vict));
                } else {
                    send_to_char(ch, "That room does not exist!\r\n");
                }
            } else {
                send_to_char(ch, "Precisa ser um numero!\r\n");
            }
            return (0);
            break;
        case 59:
            vict->points.breath = RANGE(0, vict->points.max_breath);
            affect_total(vict);
            break;
        case 60:
            vict->points.max_breath = RANGE(1, 5000);
            affect_total(vict);
            break;
        case 61:
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_TRNS);
            /* Clear PLR_HTHIEF flag when PLR_TRNS is set to on */
            if (on) {
                REMOVE_BIT_AR(PLR_FLAGS(vict), PLR_HTHIEF);
            }
            break;
        case 62:
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_GHOST);
            break;
        case 63: /* incarnations */
            GET_REMORT(vict) = RANGE(0, 1000);
            break;
        case 64: /*WAS CLASS*/
            if ((i = parse_class(*val_arg)) == CLASS_UNDEFINED) {
                send_to_char(ch, "That is not a class.\r\n");
                return (0);
            }
            TOGGLE_BIT_AR(WAS_FLAGS(vict), i);
            REMOVE_BIT_AR(PLR_FLAGS(vict), NUM_CLASSES);
            break;
        case 65: /* goal */
            if (!IS_NPC(vict)) {
                send_to_char(ch, "Goals can only be set on NPCs.\r\n");
                return (0);
            }
            if (!vict->ai_data) {
                CREATE(vict->ai_data, struct mob_ai_data, 1);
                memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                init_mob_ai_data(vict);
            }
            vict->ai_data->current_goal = RANGE(0, 9);
            break;
        case 66: /* goalroom */
            if (!IS_NPC(vict)) {
                send_to_char(ch, "Goals can only be set on NPCs.\r\n");
                return (0);
            }
            if (!vict->ai_data) {
                CREATE(vict->ai_data, struct mob_ai_data, 1);
                memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                init_mob_ai_data(vict);
            }
            rnum = real_room(value);
            if (rnum == NOWHERE && value != -1) {
                send_to_char(ch, "Room does not exist.\r\n");
                return (0);
            }
            vict->ai_data->goal_destination = (value == -1) ? NOWHERE : rnum;
            break;
        case 67: /* goalitem */
            if (!IS_NPC(vict)) {
                send_to_char(ch, "Goals can only be set on NPCs.\r\n");
                return (0);
            }
            if (!vict->ai_data) {
                CREATE(vict->ai_data, struct mob_ai_data, 1);
                memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                init_mob_ai_data(vict);
            }
            vict->ai_data->goal_item_vnum = (value == -1) ? NOTHING : value;
            break;
        case 68: /* goaltarget */
            if (!IS_NPC(vict)) {
                send_to_char(ch, "Goals can only be set on NPCs.\r\n");
                return (0);
            }
            if (!vict->ai_data) {
                CREATE(vict->ai_data, struct mob_ai_data, 1);
                memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                init_mob_ai_data(vict);
            }
            vict->ai_data->goal_target_mob_rnum = (value == -1) ? NOBODY : value;
            break;
        case 69: /* goaltimer */
            if (!IS_NPC(vict)) {
                send_to_char(ch, "Goals can only be set on NPCs.\r\n");
                return (0);
            }
            if (!vict->ai_data) {
                CREATE(vict->ai_data, struct mob_ai_data, 1);
                memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                init_mob_ai_data(vict);
            }
            vict->ai_data->goal_timer = RANGE(0, 10000);
            break;
        case 70: /* karma */
            GET_KARMA(vict) = RANGE(-1000000, 1000000);
            break;
        case 71: /* reputation */
            if (IS_NPC(vict)) {
                if (!vict->ai_data) {
                    CREATE(vict->ai_data, struct mob_ai_data, 1);
                    memset(vict->ai_data, 0, sizeof(struct mob_ai_data));
                    init_mob_ai_data(vict);
                }
                vict->ai_data->reputation = RANGE(0, 100);
            } else {
                vict->player_specials->saved.reputation = RANGE(0, 100);
            }
            break;
        case 72: /* hthief */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_HTHIEF);
            break;
        case 73: /* ia (AI-controlled character) */
            SET_OR_REMOVE(PLR_FLAGS(vict), PLR_AI);
            break;
        default:
            send_to_char(ch, "Can't set that!\r\n");
            return (0);
    }
    /* Show the new value of the variable */
    if (set_fields[mode].type == BINARY) {
        send_to_char(ch, "%s %s for %s.\r\n", set_fields[mode].cmd, ONOFF(on), GET_NAME(vict));
    } else if (set_fields[mode].type == NUMBER) {
        send_to_char(ch, "%s's %s set to %d.\r\n", GET_NAME(vict), set_fields[mode].cmd, value);
    } else
        send_to_char(ch, "%s", CONFIG_OK);

    return (1);
}

static void show_set_help(struct char_data *ch)
{
    const char *set_targets[] = {"PC", "NPC", "BOTH"};
    const char *set_types[] = {"MISC", "BINARY", "NUMBER"};
    char buf[MAX_STRING_LENGTH];
    int i, len = 0, add_len = 0;

    len =
        snprintf(buf, sizeof(buf), "%sCommand             Lvl    Who?  Type%s\r\n", CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));
    for (i = 0; *(set_fields[i].cmd) != '\n'; i++) {
        if (set_fields[i].level <= GET_LEVEL(ch)) {
            add_len = snprintf(buf + len, sizeof(buf) - len, "%-20s%i  %-4s  %-6s\r\n", set_fields[i].cmd,
                               ((int)(set_fields[i].level)), set_targets[(int)(set_fields[i].pcnpc) - 1],
                               set_types[(int)(set_fields[i].type)]);
            len += add_len;
        }
    }
    page_string(ch->desc, buf, TRUE);
}

ACMD(do_set)
{
    struct char_data *vict = NULL, *cbuf = NULL;
    char field[MAX_INPUT_LENGTH], name[MAX_INPUT_LENGTH], buf[MAX_INPUT_LENGTH];
    int mode, len, player_i = 0, retval;
    char is_file = 0, is_player = 0;

    half_chop(argument, name, buf);

    if (!strcmp(name, "file")) {
        is_file = 1;
        half_chop(buf, name, buf);
    } else if (!str_cmp(name, "help")) {
        show_set_help(ch);
        return;
    } else if (!str_cmp(name, "player")) {
        is_player = 1;
        half_chop(buf, name, buf);
    } else if (!str_cmp(name, "mob"))
        half_chop(buf, name, buf);

    half_chop(buf, field, buf);

    if (!*name || !*field) {
        send_to_char(ch, "Usage: set <victim> <field> <value>\r\n");
        send_to_char(ch, "       %sset help%s will display valid fields\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
        return;
    }

    /* find the target */
    if (!is_file) {
        if (is_player) {
            if (!(vict = get_player_vis(ch, name, NULL, FIND_CHAR_WORLD))) {
                send_to_char(ch, "There is no such player.\r\n");
                return;
            }
        } else { /* is_mob */
            if (!(vict = get_char_vis(ch, name, NULL, FIND_CHAR_WORLD))) {
                send_to_char(ch, "There is no such creature.\r\n");
                return;
            }
        }
    } else if (is_file) {
        /* try to load the player off disk */
        CREATE(cbuf, struct char_data, 1);
        clear_char(cbuf);
        CREATE(cbuf->player_specials, struct player_special_data, 1);
        new_mobile_data(cbuf);
        if ((player_i = load_char(name, cbuf)) > -1) {
            if (GET_LEVEL(cbuf) > GET_LEVEL(ch)) {
                free_char(cbuf);
                send_to_char(ch, "Sorry, you can't do that.\r\n");
                return;
            }
            vict = cbuf;
        } else {
            free_char(cbuf);
            send_to_char(ch, "There is no such player.\r\n");
            return;
        }
    }

    /* find the command in the list */
    len = strlen(field);
    for (mode = 0; *(set_fields[mode].cmd) != '\n'; mode++)
        if (!strncmp(field, set_fields[mode].cmd, len))
            break;

    if (*(set_fields[mode].cmd) == '\n') {
        retval = 0; /* skips saving below */
        send_to_char(ch, "Can't set that!\r\n");
    } else
        /* perform the set */
        retval = perform_set(ch, vict, mode, buf);

    /* save the character if a change was made */
    if (retval) {
        if (!is_file && !IS_NPC(vict))
            save_char(vict);
        if (is_file) {
            GET_PFILEPOS(cbuf) = player_i;
            save_char(cbuf);
            send_to_char(ch, "Saved in file.\r\n");
        }
    }

    /* free the memory if we allocated it earlier */
    if (is_file)
        free_char(cbuf);
}

ACMD(do_saveall)
{
    if (GET_LEVEL(ch) < LVL_BUILDER)
        send_to_char(ch, "You are not holy enough to use this privelege.\n\r");
    else {
        save_all();
        House_save_all();
        send_to_char(ch, "World and house files saved.\n\r");
    }
}

ACMD(do_links)
{
    zone_rnum zrnum;
    zone_vnum zvnum;
    room_rnum nr, to_room;
    int first, last, j;
    char arg[MAX_INPUT_LENGTH];

    skip_spaces(&argument);
    one_argument(argument, arg);

    if (!is_number(arg)) {
        zrnum = world[IN_ROOM(ch)].zone;
        zvnum = zone_table[zrnum].number;
    } else {
        zvnum = atoi(arg);
        zrnum = real_zone(zvnum);
    }

    if (zrnum == NOWHERE || zvnum == NOWHERE) {
        send_to_char(ch, "No zone was found with that number.\n\r");
        return;
    }

    last = zone_table[zrnum].top;
    first = zone_table[zrnum].bot;

    send_to_char(ch, "Zone %d is linked to the following zones:\r\n", zvnum);
    for (nr = 0; nr <= top_of_world && (GET_ROOM_VNUM(nr) <= last); nr++) {
        if (GET_ROOM_VNUM(nr) >= first) {
            for (j = 0; j < DIR_COUNT; j++) {
                if (world[nr].dir_option[j]) {
                    to_room = world[nr].dir_option[j]->to_room;
                    if (to_room != NOWHERE && (zrnum != world[to_room].zone))
                        send_to_char(ch, "%3d %-30s at %5d (%-5s) ---> %5d\r\n", zone_table[world[to_room].zone].number,
                                     zone_table[world[to_room].zone].name, GET_ROOM_VNUM(nr), dirs[j],
                                     world[to_room].number);
                }
            }
        }
    }
}

/* Zone Checker Code below */
/* mob limits */
#define MAX_DAMROLL_ALLOWED MAX(GET_LEVEL(mob) / 5, 1)
#define MAX_HITROLL_ALLOWED MAX(GET_LEVEL(mob) / 3, 1)
#define MAX_MOB_GOLD_ALLOWED GET_LEVEL(mob) * 3000
#define MAX_EXP_ALLOWED GET_LEVEL(mob) * GET_LEVEL(mob) * 120
#define MAX_LEVEL_ALLOWED LVL_IMPL
#define GET_OBJ_AVG_DAM(obj) (((GET_OBJ_VAL(obj, 2) + 1) / 2.0) * GET_OBJ_VAL(obj, 1))
/* arbitrary limit for per round dam */
#define MAX_MOB_DAM_ALLOWED 500

#define ZCMD2 zone_table[zone].cmd[cmd_no] /* fom DB.C */

/* item limits */
#define MAX_DAM_ALLOWED 50 /* for weapons - avg. dam */
#define MAX_AFFECTS_ALLOWED 3
#define MAX_OBJ_GOLD_ALLOWED 1000000

/* Armor class limits */
#define TOTAL_WEAR_CHECKS (NUM_ITEM_WEARS - 2) /* minus Wield and Take */
static struct zcheck_armor {
    bitvector_t bitvector; /* from Structs.h */
    int ac_allowed;        /* Max. AC allowed for this body part */
    char *message;         /* phrase for error message */
} zarmor[] = {{ITEM_WEAR_FINGER, 10, "Ring"},    {ITEM_WEAR_NECK, 10, "Necklace"}, {ITEM_WEAR_BODY, 10, "Body armor"},
              {ITEM_WEAR_HEAD, 10, "Head gear"}, {ITEM_WEAR_LEGS, 10, "Legwear"},  {ITEM_WEAR_FEET, 10, "Footwear"},
              {ITEM_WEAR_HANDS, 10, "Glove"},    {ITEM_WEAR_ARMS, 10, "Armwear"},  {ITEM_WEAR_SHIELD, 10, "Shield"},
              {ITEM_WEAR_ABOUT, 10, "Cloak"},    {ITEM_WEAR_WAIST, 10, "Belt"},    {ITEM_WEAR_WRIST, 10, "Wristwear"},
              {ITEM_WEAR_HOLD, 10, "Held item"}};

/* Applies limits !! Very Important: Keep these in the same order as in
   Structs.h. To ignore an apply, set max_aff to -99. These will be
   ignored if MAX_APPLIES_LIMIT = 0 */
static struct zcheck_affs {
    int aff_type;  /* from Structs.h */
    int min_aff;   /* min. allowed value */
    int max_aff;   /* max. allowed value */
    char *message; /* phrase for error message */
} zaffs[] = {{APPLY_NONE, 0, -99, "unused0"},
             {APPLY_STR, -5, 3, "strength"},
             {APPLY_DEX, -5, 3, "dexterity"},
             {APPLY_INT, -5, 3, "intelligence"},
             {APPLY_WIS, -5, 3, "wisdom"},
             {APPLY_CON, -5, 3, "constitution"},
             {APPLY_CHA, -5, 3, "charisma"},
             {APPLY_CLASS, 0, 0, "class"},
             {APPLY_LEVEL, 0, 0, "level"},
             {APPLY_AGE, -10, 10, "age"},
             {APPLY_CHAR_WEIGHT, -50, 50, "character weight"},
             {APPLY_CHAR_HEIGHT, -50, 50, "character height"},
             {APPLY_MANA, -50, 50, "mana"},
             {APPLY_HIT, -50, 50, "hit points"},
             {APPLY_MOVE, -50, 50, "movement"},
             {APPLY_GOLD, 0, 0, "gold"},
             {APPLY_EXP, 0, 0, "experience"},
             {APPLY_AC, -10, 10, "magical AC"},
             {APPLY_HITROLL, 0, -99, "hitroll"}, /* Handled seperately below */
             {APPLY_DAMROLL, 0, -99, "damroll"}, /* Handled seperately below */
             {APPLY_SAVING_PARA, -2, 2, "saving throw (paralysis)"},
             {APPLY_SAVING_ROD, -2, 2, "saving throw (rod)"},
             {APPLY_SAVING_PETRI, -2, 2, "saving throw (death)"},
             {APPLY_SAVING_BREATH, -2, 2, "saving throw (breath)"},
             {APPLY_SAVING_SPELL, -2, 2, "saving throw (spell)"}};

/* These are ABS() values. */
#define MAX_APPLY_HITROLL_TOTAL 5
#define MAX_APPLY_DAMROLL_TOTAL 5

/* room limits */
/* Off limit zones are any zones a player should NOT be able to walk to
   (ex. Limbo) */
static const int offlimit_zones[] = {0, 5, 12, 14, -1}; /* what zones can
                                                                                                                   no
                                                           room connect to (virtual num) */
#define MIN_ROOM_DESC_LENGTH                                                                                           \
    80                       /* at least one line - set to 0 to not                                                    \
                                                                care. */
#define MAX_COLOUMN_WIDTH 80 /* at most 80 chars per line */

ACMD(do_zcheck)
{
    zone_rnum zrnum;
    struct obj_data *obj;
    struct char_data *mob = NULL;
    room_vnum exroom = 0;
    int ac = 0;
    int affs = 0, tohit, todam, value;
    int i = 0, j = 0, k = 0, l = 0, m = 0,
        found = 0; /* found is used as a
                                                                      'send now' flag */
    char buf[MAX_STRING_LENGTH];
    float avg_dam;
    size_t len = 0;
    struct extra_descr_data *ext, *ext2;
    one_argument(argument, buf);

    if (!is_number(buf) || !strcmp(buf, "."))
        zrnum = world[IN_ROOM(ch)].zone;
    else
        zrnum = real_zone(atoi(buf));

    if (zrnum == NOWHERE) {
        send_to_char(ch, "Check what zone ?\r\n");
        return;
    } else
        send_to_char(ch, "Checking zone %d!\r\n", zone_table[zrnum].number);

    /* Check mobs */

    send_to_char(ch, "Checking Mobs for limits...\r\n");
    /* check mobs first */
    for (i = 0; i < top_of_mobt; i++) {
        if (real_zone_by_thing(mob_index[i].vnum) == zrnum) { /* is mob in this zone? */
            mob = &mob_proto[i];
            if (!strcmp(mob->player.name, "mob unfinished") && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Alias hasn't been set.\r\n");

            if (!strcmp(mob->player.short_descr, "the unfinished mob") && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Short description hasn't been set.\r\n");

            if (!strncmp(mob->player.long_descr, "An unfinished mob stands here.", 30) && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Long description hasn't been set.\r\n");

            if (mob->player.description && *mob->player.description) {
                if (!strncmp(mob->player.description, "It looks unfinished.", 20) && (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "- Description hasn't been set.\r\n");
                else if (strncmp(mob->player.description, "   ", 3) && (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "- Description hasn't been formatted. (/fi)\r\n");
            }

            if (GET_LEVEL(mob) > MAX_LEVEL_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Is level %d (limit: 1-%d)\r\n", GET_LEVEL(mob),
                                MAX_LEVEL_ALLOWED);

            if (GET_DAMROLL(mob) > MAX_DAMROLL_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Damroll of %d is too high (limit: %d)\r\n",
                                GET_DAMROLL(mob), MAX_DAMROLL_ALLOWED);

            if (GET_HITROLL(mob) > MAX_HITROLL_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Hitroll of %d is too high (limit: %d)\r\n",
                                GET_HITROLL(mob), MAX_HITROLL_ALLOWED);

            /* avg. dam including damroll per round of combat */
            avg_dam = (((mob->mob_specials.damsizedice / 2.0) * mob->mob_specials.damnodice) + GET_DAMROLL(mob));
            if (avg_dam > MAX_MOB_DAM_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- average damage of %4.1f is too high (limit: %d)\r\n",
                                avg_dam, MAX_MOB_DAM_ALLOWED);

            if (mob->mob_specials.damsizedice == 1 && mob->mob_specials.damnodice == 1 && GET_LEVEL(mob) == 0 &&
                (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Needs to be fixed - %sAutogenerate!%s\r\n",
                                CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));

            if (MOB_FLAGGED(mob, MOB_AGGRESSIVE) &&
                (MOB_FLAGGED(mob, MOB_AGGR_GOOD) || MOB_FLAGGED(mob, MOB_AGGR_EVIL) ||
                 MOB_FLAGGED(mob, MOB_AGGR_NEUTRAL)) &&
                (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Both aggresive and agressive to align.\r\n");

            if ((GET_GOLD(mob) > MAX_MOB_GOLD_ALLOWED) && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Set to %d Gold (limit : %d).\r\n", GET_GOLD(mob),
                                MAX_MOB_GOLD_ALLOWED);

            if (GET_EXP(mob) > MAX_EXP_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Has %ld experience (limit: %d)\r\n", GET_EXP(mob),
                                MAX_EXP_ALLOWED);
            if ((AFF_FLAGGED(mob, AFF_CHARM) || AFF_FLAGGED(mob, AFF_POISON)) && (found = 1))
                len +=
                    snprintf(buf + len, sizeof(buf) - len, "- Has illegal affection bits set (%s %s)\r\n",
                             AFF_FLAGGED(mob, AFF_CHARM) ? "CHARM" : "", AFF_FLAGGED(mob, AFF_POISON) ? "POISON" : "");

            if (!MOB_FLAGGED(mob, MOB_SENTINEL) && !MOB_FLAGGED(mob, MOB_STAY_ZONE) && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- Neither SENTINEL nor STAY_ZONE bits set.\r\n");

            if (MOB_FLAGGED(mob, MOB_SPEC) && (found = 1))
                snprintf(buf + len, sizeof(buf) - len, "- SPEC flag needs to be removed.\r\n");

            /* Additional mob checks. */
            if (found) {
                send_to_char(ch, "%s[%5d]%s %-30s: %s\r\n", CCCYN(ch, C_NRM), GET_MOB_VNUM(mob), CCYEL(ch, C_NRM),
                             GET_NAME(mob), CCNRM(ch, C_NRM));
                send_to_char(ch, "%s", buf);
            }
            /* reset buffers and found flag */
            strcpy(buf, "");
            found = 0;
            len = 0;
        } /* mob is in zone */
    } /* check mobs */

    /* Check objects */
    send_to_char(ch, "\r\nChecking Objects for limits...\r\n");
    for (i = 0; i < top_of_objt; i++) {
        if (real_zone_by_thing(obj_index[i].vnum) == zrnum) { /* is object in this zone? */
            obj = &obj_proto[i];
            switch (GET_OBJ_TYPE(obj)) {
                case ITEM_MONEY:
                    if ((value = GET_OBJ_VAL(obj, 0)) > MAX_OBJ_GOLD_ALLOWED && (found = 1))
                        len += snprintf(buf + len, sizeof(buf) - len, "- Is worth %d (money limit %d coins).\r\n",
                                        value, MAX_OBJ_GOLD_ALLOWED);
                    break;
                case ITEM_WEAPON:
                    if (GET_OBJ_VAL(obj, 3) >= NUM_ATTACK_TYPES && (found = 1))
                        len += snprintf(buf + len, sizeof(buf) - len, "- has out of range attack type %d.\r\n",
                                        GET_OBJ_VAL(obj, 3));

                    if (GET_OBJ_AVG_DAM(obj) > MAX_DAM_ALLOWED && (found = 1))
                        len += snprintf(buf + len, sizeof(buf) - len, "- Damroll is %2.1f (limit %d)\r\n",
                                        GET_OBJ_AVG_DAM(obj), MAX_DAM_ALLOWED);
                    break;
                case ITEM_ARMOR:
                    ac = GET_OBJ_VAL(obj, 0);
                    for (j = 0; j < TOTAL_WEAR_CHECKS; j++) {
                        if (CAN_WEAR(obj, zarmor[j].bitvector) && (ac > zarmor[j].ac_allowed) && (found = 1))
                            len += snprintf(buf + len, sizeof(buf) - len, "- Has AC %d (%s limit is %d)\r\n", ac,
                                            zarmor[j].message, zarmor[j].ac_allowed);
                    }
                    break;

            } /* switch on Item_Type */

            if (!CAN_WEAR(obj, ITEM_WEAR_TAKE)) {
                if ((GET_OBJ_COST(obj) || (GET_OBJ_WEIGHT(obj) && GET_OBJ_TYPE(obj) != ITEM_FOUNTAIN) ||
                     GET_OBJ_RENT(obj)) &&
                    (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len,
                                    "- is NO_TAKE, but has cost (%d) weight (%d) or rent (%d) set.\r\n",
                                    GET_OBJ_COST(obj), GET_OBJ_WEIGHT(obj), GET_OBJ_RENT(obj));
            } else {
                if (GET_OBJ_COST(obj) == 0 && (found = 1) && GET_OBJ_TYPE(obj) != ITEM_TRASH)
                    len += snprintf(buf + len, sizeof(buf) - len, "- has 0 cost (min. 1).\r\n");

                if (GET_OBJ_WEIGHT(obj) == 0 && (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "- has 0 weight (min. 1).\r\n");

                if (GET_OBJ_WEIGHT(obj) > MAX_OBJ_WEIGHT && (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "  Weight is too high: %d (limit  %d).\r\n",
                                    GET_OBJ_WEIGHT(obj), MAX_OBJ_WEIGHT);

                if (GET_OBJ_COST(obj) > MAX_OBJ_COST && (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "- has %d cost (max %d).\r\n", GET_OBJ_COST(obj),
                                    MAX_OBJ_COST);
            }

            if (GET_OBJ_LEVEL(obj) > LVL_IMMORT - 1 && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- has min level set to %d (max %d).\r\n",
                                GET_OBJ_LEVEL(obj), LVL_IMMORT - 1);

            if (obj->action_description && *obj->action_description && GET_OBJ_TYPE(obj) != ITEM_STAFF &&
                GET_OBJ_TYPE(obj) != ITEM_WAND && GET_OBJ_TYPE(obj) != ITEM_SCROLL && GET_OBJ_TYPE(obj) != ITEM_NOTE &&
                (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len,
                                "- has action_description set, but is inappropriate type.\r\n");

            /* first check for over-all affections */
            for (affs = 0, j = 0; j < MAX_OBJ_AFFECT; j++)
                if (obj->affected[j].modifier)
                    affs++;

            if (affs > MAX_AFFECTS_ALLOWED && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- has %d affects (limit %d).\r\n", affs,
                                MAX_AFFECTS_ALLOWED);

            /* check for out of range affections. */
            for (j = 0; j < MAX_OBJ_AFFECT; j++)
                if (zaffs[(int)obj->affected[j].location].max_aff !=
                        -99 && /* only
                                                                                          care
                                                                                          if
                                                                                          a
                                                                                          range
                                                                                          is
                                                                                          set
                                                                                        */
                    (obj->affected[j].modifier > zaffs[(int)obj->affected[j].location].max_aff ||
                     obj->affected[j].modifier < zaffs[(int)obj->affected[j].location].min_aff ||
                     zaffs[(int)obj->affected[j].location].min_aff == zaffs[(int)obj->affected[j].location].max_aff) &&
                    (found = 1))
                    len += snprintf(buf + len, sizeof(buf) - len, "- apply to %s is %d (limit %d - %d).\r\n",
                                    zaffs[(int)obj->affected[j].location].message, obj->affected[j].modifier,
                                    zaffs[(int)obj->affected[j].location].min_aff,
                                    zaffs[(int)obj->affected[j].location].max_aff);

            /* special handling of +hit and +dam because of +hit_n_dam */
            for (todam = 0, tohit = 0, j = 0; j < MAX_OBJ_AFFECT; j++) {
                if (obj->affected[j].location == APPLY_HITROLL)
                    tohit += obj->affected[j].modifier;
                if (obj->affected[j].location == APPLY_DAMROLL)
                    todam += obj->affected[j].modifier;
            }
            if (abs(todam) > MAX_APPLY_DAMROLL_TOTAL && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- total damroll %d out of range (limit +/-%d.\r\n",
                                todam, MAX_APPLY_DAMROLL_TOTAL);
            if (abs(tohit) > MAX_APPLY_HITROLL_TOTAL && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- total hitroll %d out of range (limit +/-%d).\r\n",
                                tohit, MAX_APPLY_HITROLL_TOTAL);

            for (ext2 = NULL, ext = obj->ex_description; ext; ext = ext->next)
                if (strncmp(ext->description, "   ", 3))
                    ext2 = ext;

            if (ext2 && (found = 1))
                snprintf(buf + len, sizeof(buf) - len, "- has unformatted extra description\r\n");
            /* Additional object checks. */
            if (found) {
                send_to_char(ch, "[%5d] %-30s: \r\n", GET_OBJ_VNUM(obj), obj->short_description);
                send_to_char(ch, "%s", buf);
            }
            strcpy(buf, "");
            len = 0;
            found = 0;
        } /* object is in zone */
    } /* check objects */

    /* Check rooms */
    send_to_char(ch, "\r\nChecking Rooms for limits...\r\n");
    for (i = 0; i < top_of_world; i++) {
        if (world[i].zone == zrnum) {
            for (j = 0; j < DIR_COUNT; j++) {
                /* check for exit, but ignore off limits if you're in an
                   offlimit zone */
                if (!world[i].dir_option[j])
                    continue;
                exroom = world[i].dir_option[j]->to_room;
                if (exroom == NOWHERE)
                    continue;
                if (world[exroom].zone == zrnum)
                    continue;
                if (world[exroom].zone == world[i].zone)
                    continue;

                for (k = 0; offlimit_zones[k] != -1; k++) {
                    if (world[exroom].zone == real_zone(offlimit_zones[k]) && (found = 1))
                        len += snprintf(buf + len, sizeof(buf) - len,
                                        "- Exit %s cannot connect to %d (zone off limits).\r\n", dirs[j],
                                        world[exroom].number);
                } /* for (k.. */
            } /* cycle directions */

            if (ROOM_FLAGGED(i, ROOM_ATRIUM) || ROOM_FLAGGED(i, ROOM_HOUSE) || ROOM_FLAGGED(i, ROOM_HOUSE_CRASH) ||
                ROOM_FLAGGED(i, ROOM_OLC) || ROOM_FLAGGED(i, ROOM_BFS_MARK))
                len +=
                    snprintf(buf + len, sizeof(buf) - len, "- Has illegal affection bits set (%s %s %s %s %s)\r\n",
                             ROOM_FLAGGED(i, ROOM_ATRIUM) ? "ATRIUM" : "", ROOM_FLAGGED(i, ROOM_HOUSE) ? "HOUSE" : "",
                             ROOM_FLAGGED(i, ROOM_HOUSE_CRASH) ? "HCRSH" : "", ROOM_FLAGGED(i, ROOM_OLC) ? "OLC" : "",
                             ROOM_FLAGGED(i, ROOM_BFS_MARK) ? "*" : "");

            if ((MIN_ROOM_DESC_LENGTH) && strlen(world[i].description) < MIN_ROOM_DESC_LENGTH && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len,
                                "- Room description is too short. (%4.4d of min. %d characters).\r\n",
                                (int)strlen(world[i].description), MIN_ROOM_DESC_LENGTH);

            if (strncmp(world[i].description, "   ", 3) && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len,
                                "- Room description not formatted with indent (/fi in the editor).\r\n");

            /* strcspan = size of text in first arg before any character in
               second arg */
            if ((strcspn(world[i].description, "\r\n") > MAX_COLOUMN_WIDTH) && (found = 1))
                len +=
                    snprintf(buf + len, sizeof(buf) - len,
                             "- Room description not wrapped at %d chars (/fi in the editor).\r\n", MAX_COLOUMN_WIDTH);

            for (ext2 = NULL, ext = world[i].ex_description; ext; ext = ext->next)
                if (strncmp(ext->description, "   ", 3))
                    ext2 = ext;

            if (ext2 && (found = 1))
                len += snprintf(buf + len, sizeof(buf) - len, "- has unformatted extra description\r\n");

            if (found) {
                send_to_char(ch, "[%5d] %-30s: \r\n", world[i].number,
                             world[i].name ? world[i].name : "An unnamed room");
                send_to_char(ch, "%s", buf);
                strcpy(buf, "");
                len = 0;
                found = 0;
            }
        } /* is room in this zone? */
    } /* checking rooms */

    for (i = 0; i < top_of_world; i++) {
        if (world[i].zone == zrnum) {
            m++;
            for (j = 0, k = 0; j < DIR_COUNT; j++)
                if (!world[i].dir_option[j])
                    k++;

            if (k == DIR_COUNT)
                l++;
        }
    }
    if (l * 3 > m)
        send_to_char(ch, "More than 1/3 of the rooms are not linked.\r\n");
}

static void mob_checkload(struct char_data *ch, mob_vnum mvnum)
{
    int cmd_no;
    zone_rnum zone;
    mob_rnum mrnum = real_mobile(mvnum);

    if (mrnum == NOBODY) {
        send_to_char(ch, "That mob does not exist.\r\n");
        return;
    }

    send_to_char(ch, "Checking load info for the mob %s...\r\n", mob_proto[mrnum].player.short_descr);

    for (zone = 0; zone <= top_of_zone_table; zone++) {
        for (cmd_no = 0; ZCMD2.command != 'S'; cmd_no++) {
            if (ZCMD2.command != 'M')
                continue;

            /* read a mobile */
            if (ZCMD2.arg1 == mrnum) {
                send_to_char(ch, "  [%5d] %s (%d MAX)\r\n", world[ZCMD2.arg3].number, world[ZCMD2.arg3].name,
                             ZCMD2.arg2);
            }
        }
    }
}

static void obj_checkload(struct char_data *ch, obj_vnum ovnum)
{
    int cmd_no;
    zone_rnum zone;
    obj_rnum ornum = real_object(ovnum);
    room_vnum lastroom_v = 0;
    room_rnum lastroom_r = 0;
    mob_rnum lastmob_r = 0;

    if (ornum == NOTHING) {
        send_to_char(ch, "That object does not exist.\r\n");
        return;
    }

    send_to_char(ch, "Checking load info for the obj %s...\r\n", obj_proto[ornum].short_description);

    for (zone = 0; zone <= top_of_zone_table; zone++) {
        for (cmd_no = 0; ZCMD2.command != 'S'; cmd_no++) {
            switch (ZCMD2.command) {
                case 'M':
                    lastroom_v = world[ZCMD2.arg3].number;
                    lastroom_r = ZCMD2.arg3;
                    lastmob_r = ZCMD2.arg1;
                    break;
                case 'O': /* read an object */
                    lastroom_v = world[ZCMD2.arg3].number;
                    lastroom_r = ZCMD2.arg3;
                    if (ZCMD2.arg1 == ornum)
                        send_to_char(ch, "  [%5d] %s (%d Max)\r\n", lastroom_v, world[lastroom_r].name, ZCMD2.arg2);
                    break;
                case 'P': /* object to object */
                    if (ZCMD2.arg1 == ornum)
                        send_to_char(ch, "  [%5d] %s (Put in another object [%d Max])\r\n", lastroom_v,
                                     world[lastroom_r].name, ZCMD2.arg2);
                    break;
                case 'G': /* obj_to_char */
                    if (ZCMD2.arg1 == ornum)
                        send_to_char(ch, "  [%5d] %s (Given to %s [%d][%d Max])\r\n", lastroom_v,
                                     world[lastroom_r].name, mob_proto[lastmob_r].player.short_descr,
                                     mob_index[lastmob_r].vnum, ZCMD2.arg2);
                    break;
                case 'E': /* object to equipment list */
                    if (ZCMD2.arg1 == ornum)
                        send_to_char(ch, "  [%5d] %s (Equipped to %s [%d][%d Max])\r\n", lastroom_v,
                                     world[lastroom_r].name, mob_proto[lastmob_r].player.short_descr,
                                     mob_index[lastmob_r].vnum, ZCMD2.arg2);
                    break;
                case 'R': /* rem obj from room */
                    lastroom_v = world[ZCMD2.arg1].number;
                    lastroom_r = ZCMD2.arg1;
                    if (ZCMD2.arg2 == ornum)
                        send_to_char(ch, "  [%5d] %s (Removed from room)\r\n", lastroom_v, world[lastroom_r].name);
                    break;
            } /* switch */
        } /* for cmd_no...... */
    } /* for zone... */
}

static void trg_checkload(struct char_data *ch, trig_vnum tvnum)
{
    int cmd_no, found = 0;
    zone_rnum zone;
    trig_rnum trnum = real_trigger(tvnum);
    room_vnum lastroom_v = 0;
    room_rnum lastroom_r = 0, k;
    mob_rnum lastmob_r = 0, i;
    obj_rnum lastobj_r = 0, j;
    struct trig_proto_list *tpl;

    if (trnum == NOTHING) {
        send_to_char(ch, "That trigger does not exist.\r\n");
        return;
    }

    send_to_char(ch, "Checking load info for the %s trigger '%s':\r\n",
                 trig_index[trnum]->proto->attach_type == MOB_TRIGGER
                     ? "mobile"
                     : (trig_index[trnum]->proto->attach_type == OBJ_TRIGGER ? "object" : "room"),
                 trig_index[trnum]->proto->name);

    for (zone = 0; zone <= top_of_zone_table; zone++) {
        for (cmd_no = 0; ZCMD2.command != 'S'; cmd_no++) {
            switch (ZCMD2.command) {
                case 'M':
                    lastroom_v = world[ZCMD2.arg3].number;
                    lastroom_r = ZCMD2.arg3;
                    lastmob_r = ZCMD2.arg1;
                    break;
                case 'O': /* read an object */
                    lastroom_v = world[ZCMD2.arg3].number;
                    lastroom_r = ZCMD2.arg3;
                    lastobj_r = ZCMD2.arg1;
                    break;
                case 'P': /* object to object */
                    lastobj_r = ZCMD2.arg1;
                    break;
                case 'G': /* obj_to_char */
                    lastobj_r = ZCMD2.arg1;
                    break;
                case 'E': /* object to equipment list */
                    lastobj_r = ZCMD2.arg1;
                    break;
                case 'R': /* rem obj from room */
                    lastroom_v = 0;
                    lastroom_r = 0;
                    lastobj_r = 0;
                    lastmob_r = 0;
                case 'T': /* trigger to something */
                    if (ZCMD2.arg2 != trnum)
                        break;
                    if (ZCMD2.arg1 == MOB_TRIGGER) {
                        send_to_char(ch, "mob [%5d] %-60s (zedit room %5d)\r\n", mob_index[lastmob_r].vnum,
                                     mob_proto[lastmob_r].player.short_descr, lastroom_v);
                        found = 1;
                    } else if (ZCMD2.arg1 == OBJ_TRIGGER) {
                        send_to_char(ch, "obj [%5d] %-60s  (zedit room %d)\r\n", obj_index[lastobj_r].vnum,
                                     obj_proto[lastobj_r].short_description, lastroom_v);
                        found = 1;
                    } else if (ZCMD2.arg1 == WLD_TRIGGER) {
                        send_to_char(ch, "room [%5d] %-60s (zedit)\r\n", lastroom_v, world[lastroom_r].name);
                        found = 1;
                    }
                    break;
            } /* switch */
        } /* for cmd_no...... */
    } /* for zone... */

    for (i = 0; i < top_of_mobt; i++) {
        if (!mob_proto[i].proto_script)
            continue;

        for (tpl = mob_proto[i].proto_script; tpl; tpl = tpl->next)
            if (tpl->vnum == tvnum) {
                send_to_char(ch, "mob [%5d] %s\r\n", mob_index[i].vnum, mob_proto[i].player.short_descr);
                found = 1;
            }
    }

    for (j = 0; j < top_of_objt; j++) {
        if (!obj_proto[j].proto_script)
            continue;

        for (tpl = obj_proto[j].proto_script; tpl; tpl = tpl->next)
            if (tpl->vnum == tvnum) {
                send_to_char(ch, "obj [%5d] %s\r\n", obj_index[j].vnum, obj_proto[j].short_description);
                found = 1;
            }
    }

    for (k = 0; k < top_of_world; k++) {
        if (!world[k].proto_script)
            continue;

        for (tpl = world[k].proto_script; tpl; tpl = tpl->next)
            if (tpl->vnum == tvnum) {
                send_to_char(ch, "room[%5d] %s\r\n", world[k].number, world[k].name);
                found = 1;
            }
    }

    if (!found)
        send_to_char(ch, "This trigger is not attached to anything.\r\n");
}

ACMD(do_checkloadstatus)
{
    char buf1[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];

    two_arguments(argument, buf1, buf2);

    if ((!*buf1) || (!*buf2) || (!isdigit(*buf2))) {
        send_to_char(ch, "Checkload <M | O | T> <vnum>\r\n");
        return;
    }

    if (LOWER(*buf1) == 'm') {
        mob_checkload(ch, atoi(buf2));
        return;
    }

    if (LOWER(*buf1) == 'o') {
        obj_checkload(ch, atoi(buf2));
        return;
    }

    if (LOWER(*buf1) == 't') {
        trg_checkload(ch, atoi(buf2));
        return;
    }
}

/* Zone Checker code above. */

/* (c) 1996-97 Erwin S. Andreasen. */
ACMD(do_copyover)
{
    FILE *fp;
    struct descriptor_data *d, *d_next;
    char buf[100], buf2[100];

    fp = fopen(COPYOVER_FILE, "w");
    if (!fp) {
        send_to_char(ch, "Copyover file not writeable, aborted.\n\r");
        return;
    }

    sprintf(buf, "\n\r *** COPYOVER by %s - please remain seated!\n\r", GET_NAME(ch));

    /* write boot_time as first line in file */
    fprintf(fp, "%ld\n", (long)boot_time);

    /* For each playing descriptor, save its state */
    for (d = descriptor_list; d; d = d_next) {
        struct char_data *och = d->character;

        /* If d is currently in someone else's body, return them. */
        if (och && d->original)
            return_to_char(och);

        /* We delete from the list , so need to save this */
        d_next = d->next;

        /* drop those logging on */
        if (!d->character || d->connected > CON_PLAYING) {
            write_to_descriptor(d->descriptor, "\n\rSorry, we are rebooting. Come back in a few minutes.\n\r");
            close_socket(d); /* throw'em out */
        } else {
            fprintf(fp, "%d %ld %s %s %s\n", d->descriptor, GET_PREF(och), GET_NAME(och), d->host, CopyoverGet(d));
            /* save och */
            GET_LOADROOM(och) = GET_ROOM_VNUM(IN_ROOM(och));
            Crash_rentsave(och, 0);
            save_char(och);
            write_to_descriptor(d->descriptor, buf);
        }
    }

    fprintf(fp, "-1\n");
    fclose(fp);

    /* exec - descriptors are inherited */
    sprintf(buf, "%d", port);
    sprintf(buf2, "-C%d", mother_desc);

    /* Ugh, seems it is expected we are 1 step above lib - this may be
       dangerous! */
    if (chdir("..") != 0) {
        log1("Error changing working directory: %s", strerror(errno));
        send_to_char(ch, "Error changing working directory: %s.", strerror(errno));
        exit(1);
    }

    /* Close reserve and other always-open files and release other resources */
    execl(EXE_FILE, "circle", buf2, buf, (char *)NULL);

    /* Failed - successful exec will not return */
    perror("do_copyover: execl");
    send_to_char(ch, "Copyover FAILED!\n\r");

    exit(1); /* too much trouble to try to recover! */
}

ACMD(do_peace)
{
    struct char_data *vict, *next_v;

    act("As $n makes a strange arcane gesture, a golden light descends\r\n"
        "from the heavens stopping all the fighting.\r\n",
        FALSE, ch, 0, 0, TO_ROOM);
    send_to_room(IN_ROOM(ch), "Everything is quite peaceful now.\r\n");
    for (vict = world[IN_ROOM(ch)].people; vict; vict = next_v) {
        next_v = vict->next_in_room;
        if (FIGHTING(vict))
            stop_fighting(vict);
        if (IS_NPC(vict))
            clearMemory(vict);
    }
}

ACMD(do_zpurge)
{
    int vroom, room, zone = 0;
    char arg[MAX_INPUT_LENGTH];
    int purge_all = FALSE;
    one_argument(argument, arg);
    if (*arg == '.' || !*arg) {
        zone = world[IN_ROOM(ch)].zone;
    } else if (is_number(arg)) {
        zone = real_zone(atoi(arg));
        if (zone == NOWHERE || zone > top_of_zone_table) {
            send_to_char(ch, "That zone doesn't exist!\r\n");
            return;
        }
    } else if (*arg == '*') {
        purge_all = TRUE;
    } else {
        send_to_char(ch, "That isn't a valid zone number!\r\n");
        return;
    }
    if (GET_LEVEL(ch) < LVL_GOD && !can_edit_zone(ch, zone)) {
        send_to_char(ch, "You can only purge your own zone!\r\n");
        return;
    }
    if (!purge_all) {
        for (vroom = zone_table[zone].bot; vroom <= zone_table[zone].top; vroom++) {
            purge_room(real_room(vroom));
        }
        send_to_char(ch, "Purged zone #%d: %s.\r\n", zone_table[zone].number, zone_table[zone].name);
        mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s purged zone %d (%s)", GET_NAME(ch),
               zone_table[zone].number, zone_table[zone].name);
    } else {
        for (room = 0; room <= top_of_world; room++) {
            purge_room(room);
        }
        send_to_char(ch, "Purged world.\r\n");
        mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s purged entire world.", GET_NAME(ch));
    }
}

/** Used to read and gather a bit of information about external log files while
 * in game.
 * Makes use of the '\t' color codes in the file status information.
 * Some of the methods used are a bit wasteful (reading through the file
 * multiple times to gather diagnostic information), but it is
 * assumed that the files read with this function will never be very large.
 * Files to be read are assumed to exist and be readable and if they aren't,
 * log the name of the missing file.
 */
ACMD(do_file)
{
    /* Local variables */
    int def_lines_to_read = 15;   /* Set the default num lines to be read. */
    int max_lines_to_read = 300;  /* Maximum number of lines to read. */
    FILE *req_file;               /* Pointer to file to be read. */
    size_t req_file_size = 0;     /* Size of file to be read. */
    int req_file_lines = 0;       /* Number of total lines in file to be read. */
    int lines_read = 0;           /* Counts total number of lines read from the
                                                     file. */
    int req_lines = 0;            /* Number of lines requested to be displayed. */
    int i;                        /* Generic loop counter. */
    int l;                        /* Marks choice of file in fields array. */
    char field[MAX_INPUT_LENGTH]; /* Holds users choice of file to be read. */
    char value[MAX_INPUT_LENGTH]; /* Holds # lines to be read, if requested.
                                   */
    char buf[MAX_STRING_LENGTH];  /* Display buffer for req_file. */

    /* Defines which files are available to read. */
    struct file_struct {
        char *cmd;          /* The 'name' of the file to view */
        char level;         /* Minimum level needed to view. */
        char *file;         /* The file location, relative to the working
                                       dir. */
        int read_backwards; /* Should the file be read backwards by
                                               default? */
    } fields[] = {
        {"xnames", LVL_GOD, XNAME_FILE, TRUE},
        {"levels", LVL_GOD, LEVELS_LOGFILE, TRUE},
        {"rip", LVL_GOD, RIP_LOGFILE, TRUE},
        {"players", LVL_GOD, NEWPLAYERS_LOGFILE, TRUE},
        {"rentgone", LVL_GOD, RENTGONE_LOGFILE, TRUE},
        {"errors", LVL_GOD, ERRORS_LOGFILE, TRUE},
        {"godcmds", LVL_GOD, GODCMDS_LOGFILE, TRUE},
        {"syslog", LVL_GOD, SYSLOG_LOGFILE, TRUE},
        {"crash", LVL_GOD, CRASH_LOGFILE, TRUE},
        {"help", LVL_GOD, HELP_LOGFILE, TRUE},
        {"changelog", LVL_GOD, CHANGE_LOG_FILE, FALSE},
        {"deletes", LVL_GOD, DELETES_LOGFILE, TRUE},
        {"restarts", LVL_GOD, RESTARTS_LOGFILE, TRUE},
        {"usage", LVL_GOD, USAGE_LOGFILE, TRUE},
        {"badpws", LVL_GOD, BADPWS_LOGFILE, TRUE},
        {"olc", LVL_GOD, OLC_LOGFILE, TRUE},
        {"trigger", LVL_GOD, TRIGGER_LOGFILE, TRUE},
        {"\n", 0, "\n", FALSE} /* This must be the last entry */
    };

    /* Initialize buffer */
    buf[0] = '\0';

    /**/
    /* End function variable set-up and initialization. */
    skip_spaces(&argument);

    /* Display usage if no argument. */
    if (!*argument) {
        send_to_char(ch, "USAGE: file <filename> <num lines>\r\n\r\nFile options:\r\n");
        for (i = 0; fields[i].level; i++)
            if (fields[i].level <= GET_LEVEL(ch))
                send_to_char(ch, "%-15s%s\r\n", fields[i].cmd, fields[i].file);
        return;
    }

    /* Begin validity checks. Is the file choice valid and accessible? */
    /**/
    /* There are some arguments, deal with them. */
    two_arguments(argument, field, value);

    for (l = 0; *(fields[l].cmd) != '\n'; l++) {
        if (!strncmp(field, fields[l].cmd, strlen(field)))
            break;
    }

    if (*(fields[l].cmd) == '\n') {
        send_to_char(ch, "'%s' is not a valid file.\r\n", field);
        return;
    }

    if (GET_LEVEL(ch) < fields[l].level) {
        send_to_char(ch, "You have not achieved a high enough level to view '%s'.\r\n", fields[l].cmd);
        return;
    }

    /* Number of lines to view. Default is 15. */
    if (!*value)
        req_lines = def_lines_to_read;
    else if (!isdigit(*value)) {
        /* This check forces the requisite positive digit and prevents
           negative numbers of lines from being read. */
        send_to_char(ch, "'%s' is not a valid number of lines to view.\r\n", value);
        return;
    } else {
        req_lines = atoi(value);
        /* Limit the maximum number of lines */
        req_lines = MIN(req_lines, max_lines_to_read);
    }

    /* Must be able to access the file on disk. */
    if (!(req_file = fopen(fields[l].file, "r"))) {
        send_to_char(ch, "The file %s can not be opened.\r\n", fields[l].file);
        mudlog(BRF, LVL_IMPL, TRUE, "SYSERR: Error opening file %s using 'file' command.", fields[l].file);
        return;
    }
    /**/
    /* End validity checks. From here on, the file should be viewable. */
    /* Diagnostic information about the file */
    req_file_size = file_sizeof(req_file);
    req_file_lines = file_numlines(req_file);

    snprintf(buf, sizeof(buf),
             "\tgFile:\tn %s\tg; Min. Level to read:\tn %d\tg; File Location:\tn %s\tg\r\n"
             "File size (bytes):\tn %ld\tg; Total num lines:\tn %d\r\n",
             fields[l].cmd, fields[l].level, fields[l].file, (long)req_file_size, req_file_lines);

    /* Should the file be 'headed' or 'tailed'? */
    if ((fields[l].read_backwards == TRUE) && (req_lines < req_file_lines)) {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "\tgReading from the tail of the file.\tn\r\n\r\n");
        lines_read = file_tail(req_file, buf, sizeof(buf), req_lines);
    } else {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "\tgReading from the head of the file.\tn\r\n\r\n");
        lines_read = file_head(req_file, buf, sizeof(buf), req_lines);
    }

    /* Since file_head and file_tail will add the overflow message, we don't
       check for status here. */
    if (lines_read == req_file_lines) {
        /* We're reading the entire file */
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "\r\n\tgEntire file returned (\tn%d \tglines).\tn\r\n",
                 lines_read);
    } else if (lines_read == max_lines_to_read) {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf),
                 "\r\n\tgMaximum number of \tn%d \tglines returned.\tn\r\n", lines_read);
    } else {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf), "\r\n%d \tglines returned.\tn\r\n", lines_read);
    }

    /* Clean up before return */
    fclose(req_file);

    page_string(ch->desc, buf, 1);
}

ACMD(do_changelog)
{
    time_t rawtime;
    char timestr[12], line[READ_SIZE], last_buf[READ_SIZE], buf[READ_SIZE];
    FILE *fl, *new;

    skip_spaces(&argument);

    if (!*argument) {
        send_to_char(ch, "Usage: changelog <change>\r\n");
        return;
    }

    sprintf(buf, "%s.bak", CHANGE_LOG_FILE);
    if (rename(CHANGE_LOG_FILE, buf)) {
        mudlog(BRF, LVL_IMPL, TRUE, "SYSERR: Error making backup changelog file (%s)", buf);
        return;
    }

    if (!(fl = fopen(buf, "r"))) {
        mudlog(BRF, LVL_IMPL, TRUE, "SYSERR: Error opening backup changelog file (%s)", buf);
        return;
    }

    if (!(new = fopen(CHANGE_LOG_FILE, "w"))) {
        mudlog(BRF, LVL_IMPL, TRUE, "SYSERR: Error opening new changelog file (%s)", CHANGE_LOG_FILE);
        return;
    }

    while (get_line(fl, line)) {
        if (*line != '[')
            fprintf(new, "%s\n", line);
        else {
            strcpy(last_buf, line);
            break;
        }
    }

    rawtime = time(0);
    strftime(timestr, sizeof(timestr), "%b %d %Y", localtime(&rawtime));

    sprintf(buf, "[%s] - %s", timestr, GET_NAME(ch));

    fprintf(new, "%s\n", buf);
    fprintf(new, "  %s\n", argument);

    if (strcmp(buf, last_buf))
        fprintf(new, "%s\n", line);

    while (get_line(fl, line))
        fprintf(new, "%s\n", line);

    fclose(fl);
    fclose(new);
    send_to_char(ch, "Change added.\r\n");
}

#define PLIST_FORMAT "Usage: plist [minlev[-maxlev]] [-n name] [-d days] [-h hours] [-i] [-m]"

ACMD(do_plist)
{
    int i, len = 0, count = 0;
    char mode, buf[MAX_STRING_LENGTH * 20], name_search[MAX_NAME_LENGTH], timestr[MAX_STRING_LENGTH];
    struct time_info_data time_away;
    int low = 0, high = LVL_IMPL, low_day = 0, high_day = 10000, low_hr = 0, high_hr = 24;

    skip_spaces(&argument);
    strcpy(buf, argument); /* strcpy: OK (sizeof: argument == buf) */
    name_search[0] = '\0';

    while (*buf) {
        char arg[MAX_INPUT_LENGTH], buf1[MAX_INPUT_LENGTH];

        half_chop(buf, arg, buf1);
        if (isdigit(*arg)) {
            if (sscanf(arg, "%d-%d", &low, &high) == 1)
                high = low;
            strcpy(buf, buf1); /* strcpy: OK (sizeof: buf1 == buf) */
        } else if (*arg == '-') {
            mode = *(arg + 1); /* just in case; we destroy arg in the switch */
            switch (mode) {
                case 'l':
                    half_chop(buf1, arg, buf);
                    sscanf(arg, "%d-%d", &low, &high);
                    break;
                case 'n':
                    half_chop(buf1, name_search, buf);
                    break;
                case 'i':
                    strcpy(buf, buf1);
                    low = LVL_IMMORT;
                    break;
                case 'm':
                    strcpy(buf, buf1);
                    high = LVL_IMMORT - 1;
                    break;
                case 'd':
                    half_chop(buf1, arg, buf);
                    if (sscanf(arg, "%d-%d", &low_day, &high_day) == 1)
                        high_day = low_day;
                    break;
                case 'h':
                    half_chop(buf1, arg, buf);
                    if (sscanf(arg, "%d-%d", &low_hr, &high_hr) == 1)
                        high_hr = low_hr;
                    break;
                default:
                    send_to_char(ch, "%s\r\n", PLIST_FORMAT);
                    return;
            }
        } else {
            send_to_char(ch, "%s\r\n", PLIST_FORMAT);
            return;
        }
    }

    len = 0;
    len += snprintf(buf + len, sizeof(buf) - len,
                    "\tW[ Id] (Lv) Name         Last\tn\r\n"
                    "%s-------------------------------------%s\r\n",
                    CCCYN(ch, C_NRM), CCNRM(ch, C_NRM));

    for (i = 0; i <= top_of_p_table; i++) {
        if (player_table[i].level < low || player_table[i].level > high)
            continue;

        time_away = *real_time_passed(time(0), player_table[i].last);

        if (*name_search && str_cmp(name_search, player_table[i].name))
            continue;

        if (time_away.day > high_day || time_away.day < low_day)
            continue;
        if (time_away.hours > high_hr || time_away.hours < low_hr)
            continue;

        strftime(timestr, sizeof(timestr), "%c", localtime(&player_table[i].last));

        len += snprintf(buf + len, sizeof(buf) - len, "[%3ld] (%2d) %c%-15s %s\r\n", player_table[i].id,
                        player_table[i].level, UPPER(*player_table[i].name), player_table[i].name + 1, timestr);
        count++;
    }
    snprintf(buf + len, sizeof(buf) - len,
             "%s-------------------------------------%s\r\n"
             "%d players listed.\r\n",
             CCCYN(ch, C_NRM), CCNRM(ch, C_NRM), count);
    page_string(ch->desc, buf, TRUE);
}

ACMD(do_wizupdate)
{
    run_autowiz();
    send_to_char(ch, "Wizlists updated.\n\r");
}

/* NOTE: This is called from perform_set */
bool change_player_name(struct char_data *ch, struct char_data *vict, char *new_name)
{
    struct char_data *temp_ch = NULL;
    int plr_i = 0, i, k;
    char old_name[MAX_NAME_LENGTH], old_pfile[50], new_pfile[50], buf[MAX_STRING_LENGTH];

    if (!ch) {
        log1("SYSERR: No char passed to change_player_name.");
        return FALSE;
    }

    if (!vict) {
        log1("SYSERR: No victim passed to change_player_name.");
        send_to_char(ch, "Invalid victim.\r\n");
        return FALSE;
    }

    if (!new_name || !(*new_name) || strlen(new_name) < 2 || strlen(new_name) > MAX_NAME_LENGTH ||
        !valid_name(new_name) || fill_word(new_name) || reserved_word(new_name)) {
        send_to_char(ch, "Invalid new name.\r\n");
        return FALSE;
    }

    /* Check that someone with new_name isn't already logged in */
    if ((temp_ch = get_player_vis(ch, new_name, NULL, FIND_CHAR_WORLD)) != NULL) {
        send_to_char(ch, "Sorry, the new name already exists.\r\n");
        return FALSE;
    } else {
        /* try to load the player off disk */
        CREATE(temp_ch, struct char_data, 1);
        clear_char(temp_ch);
        CREATE(temp_ch->player_specials, struct player_special_data, 1);
        new_mobile_data(temp_ch);
        if ((plr_i = load_char(new_name, temp_ch)) > -1) {
            free_char(temp_ch);
            send_to_char(ch, "Sorry, the new name already exists.\r\n");
            return FALSE;
        }
    }

    /* New playername is OK - find the entry in the index */
    for (i = 0; i <= top_of_p_table; i++)
        if (player_table[i].id == GET_IDNUM(vict))
            break;

    if (player_table[i].id != GET_IDNUM(vict)) {
        send_to_char(ch, "Your target was not found in the player index.\r\n");
        log1("SYSERR: Player %s, with ID %ld, could not be found in the player index.", GET_NAME(vict),
             GET_IDNUM(vict));
        return FALSE;
    }

    /* Set up a few variables that will be needed */
    sprintf(old_name, "%s", GET_NAME(vict));
    if (!get_filename(old_pfile, sizeof(old_pfile), PLR_FILE, old_name)) {
        send_to_char(ch, "Unable to ascertain player's old pfile name.\r\n");
        return FALSE;
    }
    if (!get_filename(new_pfile, sizeof(new_pfile), PLR_FILE, new_name)) {
        send_to_char(ch, "Unable to ascertain player's new pfile name.\r\n");
        return FALSE;
    }

    /* Now start changing the name over - all checks and setup have passed */
    free(player_table[i].name);                // Free the old name in the index
    player_table[i].name = strdup(new_name);   // Insert the new name
    // into
    // the index
    for (k = 0; (*(player_table[i].name + k) = LOWER(*(player_table[i].name + k))); k++)
        ;

    free(GET_PC_NAME(vict));
    GET_PC_NAME(vict) = strdup(CAP(new_name));   // Change the name in
    // the
    // victims char struct

    /* Rename the player's pfile */
    sprintf(buf, "mv %s %s", old_pfile, new_pfile);

    /* Save the changed player index - the pfile is saved by perform_set */
    save_player_index();

    mudlog(BRF, LVL_IMMORT, TRUE, "(GC) %s changed the name of %s to %s", GET_NAME(ch), old_name, new_name);

    if (vict->desc) /* Descriptor is set if the victim is logged
                                       in */
        send_to_char(vict, "Your login name has changed from %s%s%s to %s%s%s.\r\n", CCYEL(vict, C_NRM), old_name,
                     CCNRM(vict, C_NRM), CCYEL(vict, C_NRM), new_name, CCNRM(vict, C_NRM));

    return TRUE;
}

ACMD(do_zlock)
{
    zone_vnum znvnum;
    zone_rnum zn;
    char arg[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH];
    int counter = 0;
    bool fail = FALSE;

    two_arguments(argument, arg, arg2);

    if (!*arg) {
        send_to_char(ch, "Usage: %szlock <zone number>%s\r\n", QYEL, QNRM);
        send_to_char(ch, "%s       zlock list%s\r\n\r\n", QYEL, QNRM);
        send_to_char(ch, "Locks a zone so that building or editing is not possible.\r\n");
        send_to_char(ch, "The 'list' shows all currently locked zones.\r\n");
        send_to_char(ch, "'zlock all' will lock every zone with the GRID flag set.\r\n");
        send_to_char(ch, "'zlock all all' will lock every zone in the MUD.\r\n");
        return;
    }
    if (is_abbrev(arg, "all")) {
        if (GET_LEVEL(ch) < LVL_GRGOD) {
            send_to_char(ch, "You do not have sufficient access to lock all zones.\r\n");
            return;
        }
        if (!*arg2) {
            for (zn = 0; zn <= top_of_zone_table; zn++) {
                if (!ZONE_FLAGGED(zn, ZONE_NOBUILD) && ZONE_FLAGGED(zn, ZONE_GRID)) {
                    counter++;
                    SET_BIT_AR(ZONE_FLAGS(zn), ZONE_NOBUILD);
                    if (save_zone(zn)) {
                        log1("(GC) %s has locked zone %d", GET_NAME(ch), zone_table[zn].number);
                    } else {
                        fail = TRUE;
                    }
                }
            }
        } else if (is_abbrev(arg2, "all")) {
            for (zn = 0; zn <= top_of_zone_table; zn++) {
                if (!ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
                    counter++;
                    SET_BIT_AR(ZONE_FLAGS(zn), ZONE_NOBUILD);
                    if (save_zone(zn)) {
                        log1("(GC) %s has locked zone %d", GET_NAME(ch), zone_table[zn].number);
                    } else {
                        fail = TRUE;
                    }
                }
            }
        }
        if (counter == 0) {
            send_to_char(ch, "There are no unlocked zones to lock!\r\n");
            return;
        }
        if (fail) {
            send_to_char(ch, "Unable to save zone changes.  Check syslog!\r\n");
            return;
        }
        send_to_char(ch, "%d zones have now been locked.\r\n", counter);
        mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s has locked ALL zones!", GET_NAME(ch));
        return;
    }
    if (is_abbrev(arg, "list")) {
        /* Show all locked zones */
        for (zn = 0; zn <= top_of_zone_table; zn++) {
            if (ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
                if (!counter)
                    send_to_char(ch, "Locked Zones\r\n");

                send_to_char(ch, "[%s%3d%s] %s%-*s %s%-1s%s\r\n", QGRN, zone_table[zn].number, QNRM, QCYN,
                             count_color_chars(zone_table[zn].name) + 30, zone_table[zn].name, QYEL,
                             zone_table[zn].builders ? zone_table[zn].builders : "None.", QNRM);
                counter++;
            }
        }
        if (counter == 0) {
            send_to_char(ch, "There are currently no locked zones!\r\n");
        }
        return;
    } else if ((znvnum = atoi(arg)) == 0) {
        send_to_char(ch, "Usage: %szlock <zone number>%s\r\n", QYEL, QNRM);
        return;
    }

    if ((zn = real_zone(znvnum)) == NOWHERE) {
        send_to_char(ch, "That zone does not exist!\r\n");
        return;
    }

    /* Check the builder list */
    if (GET_LEVEL(ch) < LVL_GRGOD && !is_name(GET_NAME(ch), zone_table[zn].builders) && GET_OLC_ZONE(ch) != znvnum) {
        send_to_char(ch, "You do not have sufficient access to lock that zone!\r\n");
        return;
    }

    /* If we get here, player has typed 'zlock <num>' */
    if (ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
        send_to_char(ch, "Zone %d is already locked!\r\n", znvnum);
        return;
    }
    SET_BIT_AR(ZONE_FLAGS(zn), ZONE_NOBUILD);
    if (save_zone(zn)) {
        mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s has locked zone %d", GET_NAME(ch), znvnum);
    } else {
        send_to_char(ch, "Unable to save zone changes.  Check syslog!\r\n");
    }
}

ACMD(do_zunlock)
{
    zone_vnum znvnum;
    zone_rnum zn;
    char arg[MAX_INPUT_LENGTH];
    int counter = 0;
    bool fail = FALSE;

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Usage: %szunlock <zone number>%s\r\n", QYEL, QNRM);
        send_to_char(ch, "%s       zunlock list%s\r\n\r\n", QYEL, QNRM);
        send_to_char(ch, "Unlocks a 'locked' zone to allow building or editing.\r\n");
        send_to_char(ch, "The 'list' shows all currently unlocked zones.\r\n");
        send_to_char(ch, "'zunlock all' will unlock every zone in the MUD.\r\n");
        return;
    }
    if (is_abbrev(arg, "all")) {
        if (GET_LEVEL(ch) < LVL_GRGOD) {
            send_to_char(ch, "You do not have sufficient access to lock zones.\r\n");
            return;
        }
        for (zn = 0; zn <= top_of_zone_table; zn++) {
            if (ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
                counter++;
                REMOVE_BIT_AR(ZONE_FLAGS(zn), ZONE_NOBUILD);
                if (save_zone(zn)) {
                    log1("(GC) %s has unlocked zone %d", GET_NAME(ch), zone_table[zn].number);
                } else {
                    fail = TRUE;
                }
            }
        }
        if (counter == 0) {
            send_to_char(ch, "There are no locked zones to unlock!\r\n");
            return;
        }
        if (fail) {
            send_to_char(ch, "Unable to save zone changes.  Check syslog!\r\n");
            return;
        }
        send_to_char(ch, "%d zones have now been unlocked.\r\n", counter);
        mudlog(BRF, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s has unlocked ALL zones!", GET_NAME(ch));
        return;
    }
    if (is_abbrev(arg, "list")) {
        /* Show all unlocked zones */
        for (zn = 0; zn <= top_of_zone_table; zn++) {
            if (!ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
                if (!counter)
                    send_to_char(ch, "Unlocked Zones\r\n");

                send_to_char(ch, "[%s%3d%s] %s%-*s %s%-1s%s\r\n", QGRN, zone_table[zn].number, QNRM, QCYN,
                             count_color_chars(zone_table[zn].name) + 30, zone_table[zn].name, QYEL,
                             zone_table[zn].builders ? zone_table[zn].builders : "None.", QNRM);
                counter++;
            }
        }
        if (counter == 0) {
            send_to_char(ch, "There are currently no unlocked zones!\r\n");
        }
        return;
    } else if ((znvnum = atoi(arg)) == 0) {
        send_to_char(ch, "Usage: %szunlock <zone number>%s\r\n", QYEL, QNRM);
        return;
    }

    if ((zn = real_zone(znvnum)) == NOWHERE) {
        send_to_char(ch, "That zone does not exist!\r\n");
        return;
    }

    /* Check the builder list */
    if (GET_LEVEL(ch) < LVL_GRGOD && !is_name(GET_NAME(ch), zone_table[zn].builders) && GET_OLC_ZONE(ch) != znvnum) {
        send_to_char(ch, "You do not have sufficient access to unlock that zone!\r\n");
        return;
    }

    /* If we get here, player has typed 'zunlock <num>' */
    if (!ZONE_FLAGGED(zn, ZONE_NOBUILD)) {
        send_to_char(ch, "Zone %d is already unlocked!\r\n", znvnum);
        return;
    }
    REMOVE_BIT_AR(ZONE_FLAGS(zn), ZONE_NOBUILD);
    if (save_zone(zn)) {
        mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s has unlocked zone %d", GET_NAME(ch), znvnum);
    } else {
        send_to_char(ch, "Unable to save zone changes.  Check syslog!\r\n");
    }
}

/* get highest vnum in recent player list */
static int get_max_recent(void)
{
    struct recent_player *this;
    int iRet = 0;

    this = recent_list;

    while (this) {
        if (this->vnum > iRet)
            iRet = this->vnum;
        this = this->next;
    }

    return iRet;
}

/* clear an item in recent player list */
static void clear_recent(struct recent_player *this)
{
    this->vnum = 0;
    this->time = 0;
    strcpy(this->name, "");
    strcpy(this->host, "");
    this->next = NULL;
}

/* create new blank player in recent players list */
static struct recent_player *create_recent(void)
{
    struct recent_player *newrecent;

    CREATE(newrecent, struct recent_player, 1);
    clear_recent(newrecent);
    newrecent->next = recent_list;
    recent_list = newrecent;

    newrecent->vnum = get_max_recent();
    newrecent->vnum++;
    return newrecent;
}

/* Add player to recent player list */
bool AddRecentPlayer(char *chname, char *chhost, bool newplr, bool cpyplr)
{
    struct recent_player *this;
    time_t ct;
    int max_vnum;

    if (!chname || !*chname)   // dropped connection with no name
        // given
        return FALSE;

    ct = time(0); /* Grab the current time */

    this = create_recent();

    if (!this)
        return FALSE;

    this->time = ct;
    this->new_player = newplr;
    this->copyover_player = cpyplr;
    strcpy(this->host, chhost);
    strcpy(this->name, chname);
    max_vnum = get_max_recent();
    this->vnum = max_vnum; /* Possibly should be +1 ? */

    return TRUE;
}

void free_recent_players(void)
{
    struct recent_player *this;
    struct recent_player *temp;

    this = recent_list;

    while ((temp = this) != NULL) {
        this = this->next;
        free(temp);
    }
}

ACMD(do_recent)
{
    time_t ct;
    char timestr[MAX_INPUT_LENGTH], arg[MAX_INPUT_LENGTH];
    int hits = 0, limit = 0, count = 0;
    struct recent_player *this;
    bool loc;

    one_argument(argument, arg);
    if (!*arg) {
        limit = 0;
    } else {
        limit = atoi(arg);
    }

    if (GET_LEVEL(ch) >= LVL_GRGOD) { /* If High-Level Imm, then show Host IP */
        send_to_char(ch, " ID | DATE/TIME                | HOST IP                          | Player Name\r\n");
    } else {
        send_to_char(ch, " ID | DATE/TIME                | Player Name\r\n");
    }

    this = recent_list;
    while (this) {
        loc = FALSE;
        hits++;
        ct = this->time;
        strftime(timestr, sizeof(timestr), "%a %b %d %H:%M:%S %Y", localtime(&ct));

        if (*(this->host)) {
            if (!strcmp(this->host, "localhost"))
                loc = TRUE;
        }

        if ((limit == 0) || (count < limit)) {
            if (GET_LEVEL(ch) >= LVL_GRGOD) /* If High-Level Imm, then show
                                                                               Host IP */
            {
                if (this->new_player == TRUE) {
                    send_to_char(ch, "%3d | %-24.24s | %s%-32s%s | %s %s(New Player)%s\r\n", this->vnum, timestr,
                                 loc ? QRED : "", this->host, QNRM, this->name, QYEL, QNRM);
                } else if (this->copyover_player == TRUE) {
                    send_to_char(ch, "%3d | %-24.24s | %s%-32s%s | %s %s(Copyover)%s\r\n", this->vnum, timestr,
                                 loc ? QRED : "", this->host, QNRM, this->name, QCYN, QNRM);
                } else {
                    send_to_char(ch, "%3d | %-24.24s | %s%-32s%s | %s\r\n", this->vnum, timestr, loc ? QRED : "",
                                 this->host, QNRM, this->name);
                }
            } else {
                if (this->new_player == TRUE) {
                    send_to_char(ch, "%3d | %-24.24s | %s %s(New Player)%s\r\n", this->vnum, timestr, this->name, QYEL,
                                 QNRM);
                } else if (this->copyover_player == TRUE) {
                    send_to_char(ch, "%3d | %-24.24s | %s %s(Copyover)%s\r\n", this->vnum, timestr, this->name, QCYN,
                                 QNRM);
                } else {
                    send_to_char(ch, "%3d | %-24.24s | %s\r\n", this->vnum, timestr, this->name);
                }
            }
            count++;

            this = this->next;
        } else {
            this = NULL;
        }
    }

    ct = time(0); /* Grab the current time */
    strftime(timestr, sizeof(timestr), "%c", localtime(&ct));
    send_to_char(ch, "Current Server Time: %s\r\nShowing %d players since last copyover/reboot\r\n", timestr, hits);
}

ACMD(do_oset)
{
    char arg[MAX_INPUT_LENGTH];
    char arg2[MAX_INPUT_LENGTH];
    const char usage[] =
        "Usage: \r\n"
        "Options: alias, apply, longdesc, shortdesc\r\n"
        "> oset <object> <option> <value>\r\n";
    struct obj_data *obj;
    bool success = TRUE;

    if (IS_NPC(ch) || ch->desc == NULL) {
        send_to_char(ch, "oset is only usable by connected players.\r\n");
        return;
    }

    argument = one_argument(argument, arg);

    if (!*arg)
        send_to_char(ch, usage);
    else if (!(obj = get_obj_in_list_vis(ch, arg, NULL, ch->carrying)) &&
             !(obj = get_obj_in_list_vis(ch, arg, NULL, world[IN_ROOM(ch)].contents)))
        send_to_char(ch, "You don't seem to have %s %s.\r\n", AN(arg), arg);
    else {
        argument = one_argument(argument, arg2);

        if (!*arg2)
            send_to_char(ch, usage);
        else {
            if (is_abbrev(arg2, "alias") && (success = oset_alias(obj, argument)))
                send_to_char(ch, "Object alias set.\r\n");
            else if (is_abbrev(arg2, "longdesc") && (success = oset_long_description(obj, argument)))
                send_to_char(ch, "Object long description set.\r\n");
            else if (is_abbrev(arg2, "shortdesc") && (success = oset_short_description(obj, argument)))
                send_to_char(ch, "Object short description set.\r\n");
            else if (is_abbrev(arg2, "apply") && (success = oset_apply(obj, argument)))
                send_to_char(ch, "Object apply set.\r\n");
            else {
                if (!success)
                    send_to_char(ch, "%s was unsuccessful.\r\n", arg2);
                else
                    send_to_char(ch, usage);
                return;
            }
        }
    }
}

ACMD(do_plrload)
{
    char arg[MAX_INPUT_LENGTH];
    struct char_data *victim = NULL;

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Plrload quem?\r\n");
        return;
    }

    if (get_player_vis(ch, arg, 0, FIND_CHAR_WORLD)) {
        send_to_char(ch, "They are already connected!\r\n");
        return;
    }

    CREATE(victim, struct char_data, 1);
    clear_char(victim);
    CREATE(victim->player_specials, struct player_special_data, 1);
    new_mobile_data(victim);
    if ((load_char(arg, victim)) >= 0) {

        if (GET_LEVEL(victim) <= GET_LEVEL(ch)) {
            mudlog(BRF, GET_LEVEL(ch) + 1, TRUE, "(GC) %s has linkloaded %s.\n", GET_NAME(ch), GET_NAME(victim));
            Crash_load(victim);
            victim->next = character_list;
            character_list = victim;
            victim->desc = NULL;
            char_to_room(victim, IN_ROOM(ch));
            ch->desc->character = victim;
            ch->desc->original = ch;
            victim->desc = ch->desc;
            ch->desc = NULL;
        } else {
            send_to_char(ch, "Sorry, you aren't godly enough to linkload that char.\r\n");
            free_char(victim);
        }
    } else {
        send_to_char(ch, "No such player exists.\r\n");
        free(victim);
    }
    return;
}

ACMD(do_ressucite)
{
    struct char_data *vict;
    struct obj_data *corpse;
    char arg[MAX_INPUT_LENGTH];
    int cabana = 0;

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Ressucitar quem?\r\n");
        return;
    } else if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD))) {
        send_to_char(ch, "Não vejo tal jogador.\r\n");
        return;
    } else if ((ch == vict) && (GET_LEVEL(ch) < LVL_IMMORT))
        send_to_char(ch, "Engraçado, não?...\r\n");
    else if (IS_NPC(vict))
        send_to_char(ch, "Somente jogadores podem ser ressucitados.\r\n");
    else if (ALIVE(vict))
        send_to_char(ch, "Este jogador já está vivo.\r\n");
    else {
        for (corpse = object_list; corpse; corpse = corpse->next)
            if (GET_OBJ_TYPE(corpse) == ITEM_CORPSE && GET_OBJ_VAL(corpse, 0) == GET_IDNUM(vict))
                break;

        cabana = GET_HOMETOWN(vict);

        switch (cabana) {
            case 1:
                raise_online(vict, ch, corpse, r_ress_room_1, 2);
                break;
            case 2:
                raise_online(vict, ch, corpse, r_ress_room_2, 2);
                break;
            case 3:
                raise_online(vict, ch, corpse, r_ress_room_3, 2);
                break;
            default:
                raise_online(vict, ch, corpse, r_ress_room_1, 2);
                break;
        }

        if (corpse)
            extract_obj(corpse);

        send_to_char(ch, "Este jogador foi ressucitado!\r\n");
    }
    return;
}

/* Helper function to display mob quest information */
static void display_mob_quest_info(struct char_data *ch, struct char_data *mob)
{
    if (GET_MOB_QUEST(mob) != NOTHING) {
        qst_rnum quest_rnum = real_quest(GET_MOB_QUEST(mob));
        if (quest_rnum != NOTHING) {
            send_to_char(ch, "Current quest: %d (%s)\r\n", GET_MOB_QUEST(mob), QST_NAME(quest_rnum));
            send_to_char(ch, "Quest timer: %d, Quest counter: %d\r\n", GET_MOB_QUEST_TIME(mob),
                         GET_MOB_QUEST_COUNTER(mob));
        } else {
            send_to_char(ch, "Current quest: %d (INVALID - quest not found)\r\n", GET_MOB_QUEST(mob));
        }
    }
}

/*
 * Debug command to inspect mob wishlists
 */
ACMD(do_mwishlist)
{
    struct char_data *mob;
    struct mob_wishlist_item *item;
    char arg[MAX_INPUT_LENGTH];
    int count = 0;

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Usage: mwishlist <mob name or 'all'>\r\n");
        return;
    }

    if (!str_cmp(arg, "all")) {
        /* Show wishlists for all mobs in the room */
        for (mob = world[IN_ROOM(ch)].people; mob; mob = mob->next_in_room) {
            if (IS_NPC(mob) && mob->ai_data && mob->ai_data->wishlist) {
                send_to_char(ch, "\r\n--- Wishlist for %s ---\r\n", GET_NAME(mob));
                count = 0;
                for (item = mob->ai_data->wishlist; item; item = item->next) {
                    send_to_char(ch, "%d. Item %d (priority %d, added %ld seconds ago)\r\n", ++count, item->vnum,
                                 item->priority, (long)(time(0) - item->added_time));
                }
                if (count == 0) {
                    send_to_char(ch, "  (empty wishlist)\r\n");
                }
                send_to_char(ch, "Current goal: %s (%d)\r\n",
                             (mob->ai_data->current_goal >= 0 && goal_names[mob->ai_data->current_goal] &&
                              *goal_names[mob->ai_data->current_goal] != '\n')
                                 ? goal_names[mob->ai_data->current_goal]
                                 : "Unknown",
                             mob->ai_data->current_goal);
                if (mob->ai_data->goal_destination != NOWHERE) {
                    send_to_char(ch, "Goal room: %d\r\n", GET_ROOM_VNUM(mob->ai_data->goal_destination));
                }
                if (mob->ai_data->goal_item_vnum != NOTHING) {
                    send_to_char(ch, "Goal item: %d\r\n", mob->ai_data->goal_item_vnum);
                }
                if (mob->ai_data->goal_target_mob_rnum != NOBODY) {
                    send_to_char(
                        ch, "Goal target mob: %d\r\n",
                        (mob->ai_data->goal_target_mob_rnum >= 0 && mob->ai_data->goal_target_mob_rnum < top_of_mobt)
                            ? mob_index[mob->ai_data->goal_target_mob_rnum].vnum
                            : -1);
                }
                if (mob->ai_data->goal_timer > 0) {
                    send_to_char(ch, "Goal timer: %d\r\n", mob->ai_data->goal_timer);
                }
                display_mob_quest_info(ch, mob);
            }
        }
    } else {
        /* Show wishlist for specific mob */
        mob = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM);
        if (!mob) {
            send_to_char(ch, "There is no one here by that name.\r\n");
            return;
        }

        if (!IS_NPC(mob)) {
            send_to_char(ch, "That's not a mob.\r\n");
            return;
        }

        if (!mob->ai_data) {
            send_to_char(ch, "%s has no AI data.\r\n", GET_NAME(mob));
            return;
        }

        send_to_char(ch, "--- Wishlist for %s ---\r\n", GET_NAME(mob));
        count = 0;
        for (item = mob->ai_data->wishlist; item; item = item->next) {
            send_to_char(ch, "%d. Item %d (priority %d, added %ld seconds ago)\r\n", ++count, item->vnum,
                         item->priority, (long)(time(0) - item->added_time));
        }

        if (count == 0) {
            send_to_char(ch, "  (empty wishlist)\r\n");
        }

        send_to_char(ch, "Current goal: %s (%d)\r\n",
                     (mob->ai_data->current_goal >= 0 && goal_names[mob->ai_data->current_goal] &&
                      *goal_names[mob->ai_data->current_goal] != '\n')
                         ? goal_names[mob->ai_data->current_goal]
                         : "Unknown",
                     mob->ai_data->current_goal);
        if (mob->ai_data->goal_destination != NOWHERE) {
            send_to_char(ch, "Goal room: %d\r\n", GET_ROOM_VNUM(mob->ai_data->goal_destination));
        }
        if (mob->ai_data->goal_item_vnum != NOTHING) {
            send_to_char(ch, "Goal item: %d\r\n", mob->ai_data->goal_item_vnum);
        }
        if (mob->ai_data->goal_target_mob_rnum != NOBODY) {
            send_to_char(ch, "Goal target mob: %d\r\n",
                         (mob->ai_data->goal_target_mob_rnum >= 0 && mob->ai_data->goal_target_mob_rnum < top_of_mobt)
                             ? mob_index[mob->ai_data->goal_target_mob_rnum].vnum
                             : -1);
        }
        if (mob->ai_data->goal_timer > 0) {
            send_to_char(ch, "Goal timer: %d\r\n", mob->ai_data->goal_timer);
        }
        display_mob_quest_info(ch, mob);
    }
}

/*
 * Debug command to add items to a mob's wishlist for testing
 */
ACMD(do_mwant)
{
    struct char_data *mob;
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH];
    obj_vnum item_vnum;
    int priority = 150;

    two_arguments(argument, arg1, arg2);

    if (!*arg1 || !*arg2) {
        send_to_char(ch, "Usage: mwant <mob name> <item vnum> [priority]\r\n");
        return;
    }

    mob = get_char_vis(ch, arg1, NULL, FIND_CHAR_ROOM);
    if (!mob) {
        send_to_char(ch, "There is no one here by that name.\r\n");
        return;
    }

    if (!IS_NPC(mob)) {
        send_to_char(ch, "That's not a mob.\r\n");
        return;
    }

    if (!mob->ai_data) {
        send_to_char(ch, "%s has no AI data.\r\n", GET_NAME(mob));
        return;
    }

    item_vnum = atoi(arg2);
    if (item_vnum <= 0) {
        send_to_char(ch, "Invalid item vnum.\r\n");
        return;
    }

    /* Check for optional priority argument */
    if (argument && *argument) {
        char *priority_str = strstr(argument, arg2);
        if (priority_str) {
            priority_str += strlen(arg2);
            while (*priority_str && isspace(*priority_str))
                priority_str++;
            if (*priority_str && isdigit(*priority_str)) {
                priority = atoi(priority_str);
            }
        }
    }

    add_item_to_wishlist(mob, item_vnum, priority);
    send_to_char(ch, "Added item %d to %s's wishlist with priority %d.\r\n", item_vnum, GET_NAME(mob), priority);
}

/* Helper functions for gstats command */
static void calculate_gene_stats(int *values, int count, float *mean, float *median, float *std_dev, int *min_val,
                                 int *max_val)
{
    int i, sum = 0;
    float variance = 0.0;

    if (count == 0) {
        *mean = *median = *std_dev = 0.0;
        *min_val = *max_val = 0;
        return;
    }

    /* Calculate mean */
    for (i = 0; i < count; i++) {
        sum += values[i];
    }
    *mean = (float)sum / count;

    /* Sort values for median */
    for (i = 0; i < count - 1; i++) {
        int j;
        for (j = i + 1; j < count; j++) {
            if (values[i] > values[j]) {
                int temp = values[i];
                values[i] = values[j];
                values[j] = temp;
            }
        }
    }

    /* Calculate median */
    if (count % 2 == 0) {
        *median = (values[count / 2 - 1] + values[count / 2]) / 2.0;
    } else {
        *median = values[count / 2];
    }

    /* Calculate standard deviation */
    for (i = 0; i < count; i++) {
        variance += (values[i] - *mean) * (values[i] - *mean);
    }
    variance /= count;
    *std_dev = sqrt(variance);

    /* Min and max */
    *min_val = values[0];
    *max_val = values[count - 1];
}

/*
 * gstats command - Display genetics statistics for mob populations
 */
ACMD(do_gstats)
{
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH], arg3[MAX_INPUT_LENGTH];
    struct char_data *mob = NULL;
    struct char_data *proto_mob;
    mob_vnum target_vnum = NOBODY;
    zone_rnum target_zone = NOWHERE;
    int i, count = 0;
    int gene_values[1000]; /* Assume max 1000 mobs in analysis */
    float mean, median, std_dev;
    int min_val, max_val;
    char *gene_name = NULL;
    char *gene_arg = NULL;

    /* Parse all three possible arguments */
    argument = one_argument(argument, arg1);
    argument = one_argument(argument, arg2);
    one_argument(argument, arg3);

    if (!*arg1) {
        send_to_char(ch, "Usage: gstats <target> <gene>\r\n");
        send_to_char(ch, "Target can be: mob name/vnum, zone <zone_num>, or 'all'\r\n");
        send_to_char(
            ch, "Genes: wimpy, loot, equip, roam, brave, group, use, trade, quest, adventurer, follow, healing\r\n");
        return;
    }

    /* Determine the gene argument based on the target type */
    if (!str_cmp(arg1, "zone")) {
        gene_arg = arg3; /* For "zone <num> <gene>", gene is third argument */
        if (!*arg2 || !*arg3) {
            send_to_char(ch, "Usage: gstats zone <zone_number> <gene>\r\n");
            send_to_char(ch,
                         "Available genes: wimpy, loot, equip, roam, brave, group, use, trade, quest, adventurer, "
                         "follow, healing\r\n");
            return;
        }
    } else {
        gene_arg = arg2; /* For "all <gene>" or "<mobname> <gene>", gene is second argument */
        if (!*arg2) {
            send_to_char(ch, "Specify a gene to analyze.\r\n");
            send_to_char(ch,
                         "Available genes: wimpy, loot, equip, roam, brave, group, use, trade, quest, adventurer, "
                         "follow, healing\r\n");
            return;
        }
    }

    /* Determine gene type */
    if (!str_cmp(gene_arg, "wimpy"))
        gene_name = "Wimpy Tendency";
    else if (!str_cmp(gene_arg, "loot"))
        gene_name = "Loot Tendency";
    else if (!str_cmp(gene_arg, "equip"))
        gene_name = "Equip Tendency";
    else if (!str_cmp(gene_arg, "roam"))
        gene_name = "Roam Tendency";
    else if (!str_cmp(gene_arg, "brave"))
        gene_name = "Brave Prevalence";
    else if (!str_cmp(gene_arg, "group"))
        gene_name = "Group Tendency";
    else if (!str_cmp(gene_arg, "use"))
        gene_name = "Use Tendency";
    else if (!str_cmp(gene_arg, "trade"))
        gene_name = "Trade Tendency";
    else if (!str_cmp(gene_arg, "quest"))
        gene_name = "Quest Tendency";
    else if (!str_cmp(gene_arg, "adventurer"))
        gene_name = "Adventurer Tendency";
    else if (!str_cmp(gene_arg, "follow"))
        gene_name = "Follow Tendency";
    else if (!str_cmp(gene_arg, "healing") || !str_cmp(gene_arg, "bandage"))
        gene_name = "Healing Tendency";
    else {
        send_to_char(ch,
                     "Invalid gene. Available: wimpy, loot, equip, roam, brave, group, use, trade, quest, adventurer, "
                     "follow, healing\r\n");
        return;
    }

    /* Determine target scope */
    if (!str_cmp(arg1, "zone")) {
        if (!isdigit(*arg2)) {
            send_to_char(ch, "Zone analysis requires a zone number.\r\n");
            send_to_char(ch, "Usage: gstats zone <zone_number> <gene>\r\n");
            return;
        }
        target_zone = real_zone(atoi(arg2));
        if (target_zone == NOWHERE) {
            send_to_char(ch, "No such zone.\r\n");
            return;
        }
    } else if (!str_cmp(arg1, "all")) {
        /* Analyze all mobs */
        target_zone = NOWHERE;
        target_vnum = NOBODY;
    } else {
        /* Try to find specific mob */
        if (isdigit(*arg1)) {
            target_vnum = atoi(arg1);
            if (real_mobile(target_vnum) == NOBODY) {
                send_to_char(ch, "No mobile with that vnum.\r\n");
                return;
            }
        } else {
            mob = get_char_vis(ch, arg1, NULL, FIND_CHAR_WORLD);
            if (!mob || !IS_NPC(mob)) {
                send_to_char(ch, "No such mobile found.\r\n");
                return;
            }
            target_vnum = GET_MOB_VNUM(mob);
        }
    }

    /* Collect genetic data */
    count = 0;
    for (i = 0; i <= top_of_mobt; i++) {
        proto_mob = &mob_proto[i];

        /* Check if this mob matches our criteria */
        if (target_vnum != NOBODY && GET_MOB_VNUM(proto_mob) != target_vnum)
            continue;
        if (target_zone != NOWHERE && real_zone_by_thing(GET_MOB_VNUM(proto_mob)) != target_zone)
            continue;

        /* Skip if no genetics data */
        if (!proto_mob->ai_data)
            continue;

        /* Extract the requested gene value */
        int gene_value = 0;
        if (!str_cmp(gene_arg, "wimpy"))
            gene_value = proto_mob->ai_data->genetics.wimpy_tendency;
        else if (!str_cmp(gene_arg, "loot"))
            gene_value = proto_mob->ai_data->genetics.loot_tendency;
        else if (!str_cmp(gene_arg, "equip"))
            gene_value = proto_mob->ai_data->genetics.equip_tendency;
        else if (!str_cmp(gene_arg, "roam"))
            gene_value = proto_mob->ai_data->genetics.roam_tendency;
        else if (!str_cmp(gene_arg, "brave"))
            gene_value = proto_mob->ai_data->genetics.brave_prevalence;
        else if (!str_cmp(gene_arg, "group"))
            gene_value = proto_mob->ai_data->genetics.group_tendency;
        else if (!str_cmp(gene_arg, "use"))
            gene_value = proto_mob->ai_data->genetics.use_tendency;
        else if (!str_cmp(gene_arg, "trade"))
            gene_value = proto_mob->ai_data->genetics.trade_tendency;
        else if (!str_cmp(gene_arg, "quest"))
            gene_value = proto_mob->ai_data->genetics.quest_tendency;
        else if (!str_cmp(gene_arg, "adventurer"))
            gene_value = proto_mob->ai_data->genetics.adventurer_tendency;
        else if (!str_cmp(gene_arg, "follow"))
            gene_value = proto_mob->ai_data->genetics.follow_tendency;
        else if (!str_cmp(gene_arg, "healing") || !str_cmp(gene_arg, "bandage"))
            gene_value = proto_mob->ai_data->genetics.healing_tendency;

        if (count < 1000) {
            gene_values[count++] = gene_value;
        }
    }

    if (count == 0) {
        send_to_char(ch, "No mobs found with genetics data matching the criteria.\r\n");
        return;
    }

    /* Calculate statistics */
    calculate_gene_stats(gene_values, count, &mean, &median, &std_dev, &min_val, &max_val);

    /* Display results */
    send_to_char(ch, "\r\n%s--- Genetics Statistics for %s ---%s\r\n", CCYEL(ch, C_NRM), gene_name, CCNRM(ch, C_NRM));

    if (target_vnum != NOBODY) {
        send_to_char(ch, "%sTarget:%s Mob vnum %d population\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), target_vnum);
    } else if (target_zone != NOWHERE) {
        send_to_char(ch, "%sTarget:%s Zone %d mobs\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM),
                     zone_table[target_zone].number);
    } else {
        send_to_char(ch, "%sTarget:%s All mobs in the world\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    }

    send_to_char(ch, "%sSample Size:%s %d mobs\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), count);
    send_to_char(ch, "%sMean:%s %.2f\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), mean);
    send_to_char(ch, "%sMedian:%s %.2f\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), median);
    send_to_char(ch, "%sStandard Deviation:%s %.2f\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), std_dev);
    send_to_char(ch, "%sMinimum:%s %d\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), min_val);
    send_to_char(ch, "%sMaximum:%s %d\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM), max_val);

    /* Distribution histogram */
    send_to_char(ch, "\r\n%sDistribution (0-100 range):%s\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    int ranges[10] = {0}; /* 0-9, 10-19, ..., 90-99 */
    for (i = 0; i < count; i++) {
        int range_idx = gene_values[i] / 10;
        if (range_idx > 9)
            range_idx = 9;
        ranges[range_idx]++;
    }

    for (i = 0; i < 10; i++) {
        char bar[21] = "";
        int bar_len = (ranges[i] * 20) / count;
        if (bar_len > 20)
            bar_len = 20;

        int j;
        for (j = 0; j < bar_len; j++) {
            bar[j] = '#';
        }
        bar[bar_len] = '\0';

        send_to_char(ch, "%2d-%2d: %-20s (%d mobs)\r\n", i * 10, i * 10 + 9, bar, ranges[i]);
    }
}

/*
 * Display retained skills for mortals in user-friendly format
 */
static void show_retained_skills(struct char_data *ch)
{
    int found = 0;
    int incarnation;
    int class_num;

    if (!ch) {
        return; /* Safety check - should never happen */
    }

    if (IS_NPC(ch)) {
        send_to_char(ch, "NPCs não têm habilidades de remort.\r\n");
        return;
    }

    if (!ch->player_specials) {
        send_to_char(ch, "Erro: dados do jogador não disponíveis.\r\n");
        return; /* Safety check for NULL player_specials */
    }

    send_to_char(ch, "\r\n@cHabilidades e Magias Levadas por Remort@n\r\n");
    send_to_char(ch, "@c=====================================================@n\r\n\r\n");

    for (int i = 1; i <= MAX_SKILLS; i++) {
        if (ch->player_specials->saved.retained_skills[i] > 0) {
            incarnation = ch->player_specials->saved.retained_skill_incarnation[i];

            /* Get the class from class_history if we know the incarnation */
            if (incarnation >= 0 && incarnation < 100 && ch->player_specials->saved.class_history[incarnation] >= 0) {
                class_num = ch->player_specials->saved.class_history[incarnation];
                if (class_num < NUM_CLASSES) {
                    send_to_char(ch, "[ %-20s ] ---- [ %-10s ] ---- [ %dª enc. ]\r\n", skill_name(i),
                                 pc_class_types[class_num], incarnation + 1); /* +1 because incarnations start at 0 */
                } else {
                    /* Fallback for out-of-bounds class_num */
                    send_to_char(ch, "[ %-20s ] ---- [ %-10s ] ---- [ %dª enc. ]\r\n", skill_name(i), "desconhecida",
                                 incarnation + 1);
                }
            } else {
                /* Fallback for old data without incarnation info */
                send_to_char(ch, "[ %-20s ] ---- [ %-10s ] ---- [ ??? ]\r\n", skill_name(i), "desconhecida");
            }
            found++;
        }
    }

    if (!found) {
        send_to_char(ch, "Você ainda não possui habilidades de remort.\r\n");
    } else {
        send_to_char(ch, "\r\n@cTotal: %d habilidades/magias de remort.@n\r\n", found);
    }
}

/*
 * rskill command - Manage retained skills for players (gods) or view them (mortals)
 */
ACMD(do_rskill)
{
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH], arg3[MAX_INPUT_LENGTH];
    struct char_data *vict = NULL;
    int skill_num, skill_value;

    /* Mortals can only view their own retained skills */
    if (GET_LEVEL(ch) < LVL_GOD) {
        show_retained_skills(ch);
        return;
    }

    /* Only gods/admins get past this point */
    one_argument(two_arguments(argument, arg1, arg2), arg3);

    if (!*arg1) {
        send_to_char(ch, "Usage: rskill <player> <list|add|remove> [skill_num] [value]\r\n");
        send_to_char(ch, "       rskill <player> list - Show all retained skills\r\n");
        send_to_char(ch, "       rskill <player> add <skill_num> <value> - Add/set retained skill\r\n");
        send_to_char(ch, "       rskill <player> remove <skill_num> - Remove retained skill\r\n");
        return;
    }

    /* Find the target player */
    if (!(vict = get_player_vis(ch, arg1, NULL, FIND_CHAR_WORLD))) {
        send_to_char(ch, "There is no such player online.\r\n");
        return;
    }

    if (IS_NPC(vict)) {
        send_to_char(ch, "You can't manage retained skills for NPCs.\r\n");
        return;
    }

    if (!vict->player_specials) {
        send_to_char(ch, "Error: Player data not available.\r\n");
        return; /* Safety check for NULL player_specials */
    }

    if (!*arg2) {
        send_to_char(ch, "Specify an action: list, add, or remove.\r\n");
        return;
    }

    if (!str_cmp(arg2, "list")) {
        /* List all retained skills */
        int found = 0;
        send_to_char(ch, "\r\nRetained skills for %s:\r\n", GET_NAME(vict));
        send_to_char(ch, "Skill#  Value  Skill Name\r\n");
        send_to_char(ch, "------  -----  ----------\r\n");

        for (int i = 1; i <= MAX_SKILLS; i++) {
            if (vict->player_specials->saved.retained_skills[i] > 0) {
                send_to_char(ch, "%6d  %5d  %s\r\n", i, vict->player_specials->saved.retained_skills[i], skill_name(i));
                found++;
            }
        }

        if (!found) {
            send_to_char(ch, "No retained skills found.\r\n");
        } else {
            send_to_char(ch, "\r\nTotal: %d retained skills.\r\n", found);
        }
        return;
    }

    if (!str_cmp(arg2, "add")) {
        char arg4[MAX_INPUT_LENGTH];

        if (!*arg3) {
            send_to_char(ch, "Specify a skill number to add.\r\n");
            return;
        }

        skill_num = atoi(arg3);
        if (skill_num < 1 || skill_num > MAX_SKILLS) {
            send_to_char(ch, "Skill number must be between 1 and %d.\r\n", MAX_SKILLS);
            return;
        }

        /* Check if there's a 4th argument for skill value */
        one_argument(argument, arg4); /* Skip first 3 args */
        one_argument(argument + strlen(arg1) + 1, arg4);
        one_argument(argument + strlen(arg1) + strlen(arg2) + 2, arg4);
        one_argument(argument + strlen(arg1) + strlen(arg2) + strlen(arg3) + 3, arg4);

        if (*arg4) {
            skill_value = atoi(arg4);
            if (skill_value < 1 || skill_value > 100) {
                send_to_char(ch, "Skill value must be between 1 and 100.\r\n");
                return;
            }
        } else {
            skill_value = GET_SKILL(vict, skill_num);
            if (skill_value <= 0) {
                send_to_char(ch, "Player doesn't know that skill. Specify a value.\r\n");
                return;
            }
        }

        vict->player_specials->saved.retained_skills[skill_num] = skill_value;
        /* Set incarnation to current for manually added skills */
        vict->player_specials->saved.retained_skill_incarnation[skill_num] =
            vict->player_specials->saved.num_incarnations;
        send_to_char(ch, "Added retained skill %d (%s) with value %d for %s.\r\n", skill_num, skill_name(skill_num),
                     skill_value, GET_NAME(vict));
        return;
    }

    if (!str_cmp(arg2, "remove")) {
        if (!*arg3) {
            send_to_char(ch, "Specify a skill number to remove.\r\n");
            return;
        }

        skill_num = atoi(arg3);
        if (skill_num < 1 || skill_num > MAX_SKILLS) {
            send_to_char(ch, "Skill number must be between 1 and %d.\r\n", MAX_SKILLS);
            return;
        }

        if (vict->player_specials->saved.retained_skills[skill_num] <= 0) {
            send_to_char(ch, "Player doesn't have that skill retained.\r\n");
            return;
        }

        int old_value = vict->player_specials->saved.retained_skills[skill_num];
        vict->player_specials->saved.retained_skills[skill_num] = 0;
        vict->player_specials->saved.retained_skill_incarnation[skill_num] = -1;
        send_to_char(ch, "Removed retained skill %d (%s, was %d%%) from %s.\r\n", skill_num, skill_name(skill_num),
                     old_value, GET_NAME(vict));
        return;
    }

    send_to_char(ch, "Invalid action. Use: list, add, or remove.\r\n");
}

/*
 * rstats command - Display remort and skill statistics
 */
ACMD(do_rstats)
{
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH];
    struct char_data *target_player = NULL;
    int i;

    two_arguments(argument, arg1, arg2);

    if (!*arg1) {
        send_to_char(ch, "Usage: rstats <type> [target]\r\n");
        send_to_char(ch, "Types:\r\n");
        send_to_char(ch, "  classes     - Most/least prevalent classes across all players\r\n");
        send_to_char(ch, "  skills      - Most popular retained skills across all players\r\n");
        send_to_char(ch, "  player <name> - Show individual player's class history and skills\r\n");
        return;
    }

    if (!str_cmp(arg1, "classes")) {
        /* Analyze class distribution across all players */
        int class_counts[NUM_CLASSES] = {0};
        int total_players = 0;

        /* Count online players */
        struct descriptor_data *d;
        for (d = descriptor_list; d; d = d->next) {
            if (STATE(d) != CON_PLAYING || !d->character || IS_NPC(d->character))
                continue;

            total_players++;
            /* Count class history */
            for (i = 0; i < NUM_CLASSES; i++) {
                if (WAS_FLAGGED(d->character, i)) {
                    class_counts[i]++;
                }
            }
        }

        send_to_char(ch, "\r\n@Y--- Class Distribution Statistics ---@n\r\n");
        send_to_char(ch, "@WTotal Players Analyzed:@n %d (online only)\r\n\r\n", total_players);

        if (total_players == 0) {
            send_to_char(ch, "No players found to analyze.\r\n");
            return;
        }

        /* Sort classes by prevalence */
        struct class_stat_s {
            int class_num;
            int count;
            float percentage;
        } class_stats[NUM_CLASSES];
        int j;

        for (i = 0; i < NUM_CLASSES; i++) {
            class_stats[i].class_num = i;
            class_stats[i].count = class_counts[i];
            class_stats[i].percentage = (float)class_counts[i] * 100.0 / total_players;
        }

        /* Simple bubble sort by count */
        for (i = 0; i < NUM_CLASSES - 1; i++) {
            for (j = i + 1; j < NUM_CLASSES; j++) {
                if (class_stats[i].count < class_stats[j].count) {
                    struct class_stat_s temp = class_stats[i];
                    class_stats[i] = class_stats[j];
                    class_stats[j] = temp;
                }
            }
        }

        send_to_char(ch, "@WRank  Class      Count   Percentage@n\r\n");
        send_to_char(ch, "----  ---------  -----   ----------\r\n");

        for (i = 0; i < NUM_CLASSES; i++) {
            send_to_char(ch, "%4d  %-9s  %5d   %6.1f%%\r\n", i + 1, pc_class_types[class_stats[i].class_num],
                         class_stats[i].count, class_stats[i].percentage);
        }

        return;
    }

    if (!str_cmp(arg1, "skills")) {
        /* Analyze retained skill distribution */
        int skill_counts[MAX_SKILLS + 1] = {0};
        int total_players = 0;

        /* Count online players and their retained skills */
        struct descriptor_data *d;
        for (d = descriptor_list; d; d = d->next) {
            if (STATE(d) != CON_PLAYING || !d->character || IS_NPC(d->character))
                continue;

            total_players++;
            for (i = 1; i <= MAX_SKILLS; i++) {
                if (d->character->player_specials->saved.retained_skills[i] > 0) {
                    skill_counts[i]++;
                }
            }
        }

        send_to_char(ch, "\r\n@Y--- Retained Skills Statistics ---@n\r\n");
        send_to_char(ch, "@WTotal Players Analyzed:@n %d (online only)\r\n\r\n", total_players);

        if (total_players == 0) {
            send_to_char(ch, "No players found to analyze.\r\n");
            return;
        }

        /* Find top 20 most popular retained skills */
        struct skill_stat_s {
            int skill_num;
            int count;
            float percentage;
        } top_skills[20];
        int top_count = 0;
        int j;
        for (i = 1; i <= MAX_SKILLS && top_count < 20; i++) {
            if (skill_counts[i] > 0) {
                top_skills[top_count].skill_num = i;
                top_skills[top_count].count = skill_counts[i];
                top_skills[top_count].percentage = (float)skill_counts[i] * 100.0 / total_players;
                top_count++;
            }
        }

        /* Sort by count */
        for (i = 0; i < top_count - 1; i++) {
            for (j = i + 1; j < top_count; j++) {
                if (top_skills[i].count < top_skills[j].count) {
                    struct skill_stat_s temp = top_skills[i];
                    top_skills[i] = top_skills[j];
                    top_skills[j] = temp;
                }
            }
        }

        send_to_char(ch, "@WTop Retained Skills:@n\r\n");
        send_to_char(ch, "Rank  Skill#  Count   %%     Skill Name\r\n");
        send_to_char(ch, "----  ------  -----   ----  ----------\r\n");

        for (i = 0; i < top_count && i < 15; i++) {
            send_to_char(ch, "%4d  %6d  %5d  %5.1f%%  %s\r\n", i + 1, top_skills[i].skill_num, top_skills[i].count,
                         top_skills[i].percentage, skill_name(top_skills[i].skill_num));
        }

        return;
    }

    if (!str_cmp(arg1, "player")) {
        if (!*arg2) {
            send_to_char(ch, "Specify a player name to analyze.\r\n");
            return;
        }

        /* Find the target player */
        if (!(target_player = get_player_vis(ch, arg2, NULL, FIND_CHAR_WORLD))) {
            send_to_char(ch, "There is no such player online.\r\n");
            return;
        }

        if (IS_NPC(target_player)) {
            send_to_char(ch, "You can't analyze NPCs.\r\n");
            return;
        }

        send_to_char(ch, "\r\n@Y--- Player Analysis: %s ---@n\r\n", GET_NAME(target_player));
        send_to_char(ch, "@WCurrent Class:@n %s\r\n", pc_class_types[GET_CLASS(target_player)]);
        send_to_char(ch, "@WRemort Count:@n %d\r\n", GET_REMORT(target_player));

        /* Show class progression history */
        send_to_char(ch, "\r\n@WClass Progression History:@n\r\n");
        int has_history = 0;
        for (i = 0; i < GET_REMORT(target_player) && i < 100; i++) {
            int class_num = target_player->player_specials->saved.class_history[i];
            if (class_num >= 0 && class_num < NUM_CLASSES) {
                if (!has_history) {
                    send_to_char(ch, "  ");
                    has_history = 1;
                } else {
                    send_to_char(ch, " -> ");
                }
                send_to_char(ch, "%s", pc_class_types[class_num]);
            }
        }
        if (has_history) {
            send_to_char(ch, " -> %s (current)\r\n", pc_class_types[GET_CLASS(target_player)]);
        } else {
            send_to_char(ch, "  No progression history recorded.\r\n");
        }

        /* Show class history */
        send_to_char(ch, "\r\n@WClasses Ever Experienced:@n\r\n");
        int class_history_count = 0;
        for (i = 0; i < NUM_CLASSES; i++) {
            if (WAS_FLAGGED(target_player, i)) {
                send_to_char(ch, "  %s\r\n", pc_class_types[i]);
                class_history_count++;
            }
        }

        if (class_history_count == 0) {
            send_to_char(ch, "  No previous incarnations recorded.\r\n");
        }

        /* Show retained skills */
        send_to_char(ch, "\r\n@WRetained Skills:@n\r\n");
        int retained_count = 0;
        for (i = 1; i <= MAX_SKILLS; i++) {
            if (target_player->player_specials->saved.retained_skills[i] > 0) {
                send_to_char(ch, "  %3d. %s (%d%%)\r\n", i, skill_name(i),
                             target_player->player_specials->saved.retained_skills[i]);
                retained_count++;
            }
        }

        if (retained_count == 0) {
            send_to_char(ch, "  No retained skills.\r\n");
        } else {
            send_to_char(ch, "\r\n@WTotal Retained Skills:@n %d\r\n", retained_count);
        }

        return;
    }

    send_to_char(ch, "Invalid statistics type. Use: classes, skills, or player <name>\r\n");
}

ACMD(do_portal)
{
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH], arg3[MAX_INPUT_LENGTH], arg4[MAX_INPUT_LENGTH],
        arg5[MAX_INPUT_LENGTH];
    char timer_buf[32];
    int timer = 10, bidirectional = 0, min_level = 1;
    room_vnum dest_vnum;
    room_rnum dest_room;
    struct obj_data *portal;

    /* Parse arguments */
    argument = one_argument(argument, arg1);
    argument = one_argument(argument, arg2);
    argument = one_argument(argument, arg3);
    argument = one_argument(argument, arg4);
    argument = one_argument(argument, arg5);

    /* No arguments - list all portals */
    if (!*arg1) {
        struct obj_data *obj;
        int found = 0;

        send_to_char(ch, "Portal objects in the world:\r\n");

        for (obj = object_list; obj; obj = obj->next) {
            if (GET_OBJ_TYPE(obj) == ITEM_PORTAL) {
                room_rnum portal_room = obj->in_room;
                room_vnum portal_dest = GET_OBJ_VAL(obj, 0);
                int portal_level = GET_OBJ_VAL(obj, 1);
                int portal_timer = GET_OBJ_TIMER(obj);

                send_to_char(ch, "Portal: %s\r\n", obj->short_description);
                send_to_char(ch, "  From: %s [%d]\r\n", portal_room != NOWHERE ? world[portal_room].name : "Inventory",
                             portal_room != NOWHERE ? world[portal_room].number : -1);
                send_to_char(ch, "  To: Room [%d]\r\n", portal_dest);
                send_to_char(ch, "  Level: %d\r\n", portal_level);

                if (portal_timer == 999) {
                    strlcpy(timer_buf, "Infinite", sizeof(timer_buf));
                } else if (portal_timer == 0) {
                    strlcpy(timer_buf, "Expired", sizeof(timer_buf));
                } else {
                    snprintf(timer_buf, sizeof(timer_buf), "%d tick%s remaining", portal_timer,
                             portal_timer == 1 ? "" : "s");
                }
                send_to_char(ch, "  Timer: %s\r\n", timer_buf);
                send_to_char(ch, "\r\n");
                found++;
            }
        }

        if (!found) {
            send_to_char(ch, "No portals found in the world.\r\n");
        }
        return;
    }

    /* Parse flags and arguments */
    char *current_arg = arg1;
    int arg_pos = 1;

    /* Parse flags */
    while (current_arg && *current_arg == '-') {
        if (!strcmp(current_arg, "-d")) {
            bidirectional = 1;
            arg_pos++;
            current_arg = (arg_pos == 2) ? arg2 : (arg_pos == 3) ? arg3 : (arg_pos == 4) ? arg4 : arg5;
        } else if (!strcmp(current_arg, "-t")) {
            /* Next argument should be timer value */
            arg_pos++;
            current_arg = (arg_pos == 2) ? arg2 : (arg_pos == 3) ? arg3 : (arg_pos == 4) ? arg4 : arg5;
            if (!current_arg || !*current_arg) {
                send_to_char(ch, "Usage: portal [-d] [-l <level>] [-t <timer>] <dest_room>\r\n");
                return;
            }
            timer = atoi(current_arg);
            arg_pos++;
            current_arg = (arg_pos == 2) ? arg2 : (arg_pos == 3) ? arg3 : (arg_pos == 4) ? arg4 : arg5;
        } else if (!strcmp(current_arg, "-l")) {
            /* Next argument should be level value */
            arg_pos++;
            current_arg = (arg_pos == 2) ? arg2 : (arg_pos == 3) ? arg3 : (arg_pos == 4) ? arg4 : arg5;
            if (!current_arg || !*current_arg) {
                send_to_char(ch, "Usage: portal [-d] [-l <level>] [-t <timer>] <dest_room>\r\n");
                return;
            }
            min_level = atoi(current_arg);
            arg_pos++;
            current_arg = (arg_pos == 2) ? arg2 : (arg_pos == 3) ? arg3 : (arg_pos == 4) ? arg4 : arg5;
        } else {
            send_to_char(ch, "Unknown flag: %s\r\n", current_arg);
            send_to_char(ch, "Usage: portal [-d] [-l <level>] [-t <timer>] <dest_room>\r\n");
            return;
        }
    }

    /* Current_arg should now be the destination room */
    if (!current_arg || !*current_arg) {
        send_to_char(ch, "Usage: portal [-d] [-l <level>] [-t <timer>] <dest_room>\r\n");
        return;
    }
    dest_vnum = atoi(current_arg);

    /* Validate destination room */
    if ((dest_room = real_room(dest_vnum)) == NOWHERE) {
        send_to_char(ch, "That destination room does not exist.\r\n");
        return;
    }

    /* Validate timer if provided */
    if (timer < 0) {
        send_to_char(ch, "Timer must be a non-negative number.\r\n");
        return;
    }

    /* Validate level if provided */
    if (min_level < 1 || min_level > LVL_IMPL) {
        send_to_char(ch, "Level must be between 1 and %d.\r\n", LVL_IMPL);
        return;
    }

    /* Create the portal from current room to destination */
    portal = create_obj();

    /* Set portal properties */
    portal->name = strdup("portal");
    portal->short_description = strdup("Um portal divino");
    portal->description = strdup("Um portal divino está flutuando aqui.\r\n");

    GET_OBJ_TYPE(portal) = ITEM_PORTAL;
    GET_OBJ_VAL(portal, 0) = dest_vnum; /* Destination room */
    GET_OBJ_VAL(portal, 1) = min_level; /* Minimum level requirement */
    GET_OBJ_TIMER(portal) = timer;      /* Timer (-1 for infinite) */
    GET_OBJ_WEIGHT(portal) = 1;

    /* Place portal in current room */
    obj_to_room(portal, IN_ROOM(ch));

    act("$n modifica as energias magicas presentes.", TRUE, ch, 0, 0, TO_ROOM);
    act("$p aparece repentinamente!", FALSE, ch, portal, 0, TO_ROOM);
    act("Você cria $p.", FALSE, ch, portal, 0, TO_CHAR);

    /* Create bidirectional portal if requested */
    if (bidirectional) {
        struct obj_data *return_portal;

        return_portal = create_obj();

        /* Set return portal properties */
        return_portal->name = strdup("portal");
        return_portal->short_description = strdup("um portal divino");
        return_portal->description = strdup("Um portal divino está flutuando aqui.\r\n");

        GET_OBJ_TYPE(return_portal) = ITEM_PORTAL;
        GET_OBJ_VAL(return_portal, 0) = world[IN_ROOM(ch)].number; /* Return to current room */
        GET_OBJ_VAL(return_portal, 1) = min_level;                 /* Same level requirement */
        GET_OBJ_TIMER(return_portal) = timer;                      /* Same timer */
        GET_OBJ_WEIGHT(return_portal) = 1;

        /* Place return portal in destination room */
        obj_to_room(return_portal, dest_room);

        /* Notify destination room */
        act("$p aparece repentinamente!", FALSE, 0, return_portal, 0, TO_ROOM);

        send_to_char(ch, "Um portal de retorno foi criado em %d.\r\n", dest_vnum);
    }

    /* Log the action */
    if (timer == 999) {
        strlcpy(timer_buf, "infinite", sizeof(timer_buf));
    } else {
        snprintf(timer_buf, sizeof(timer_buf), "%d", timer);
    }

    mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "(GC) %s created portal%s from %d to %d (timer: %s)",
           GET_NAME(ch), bidirectional ? "s" : "", world[IN_ROOM(ch)].number, dest_vnum, timer_buf);
}

/* Global array to track disabled commands */
static bool *disabled_cmd = NULL;
static int num_of_cmds = 0;

void init_disabled_commands(void)
{
    int i;

    /* Count commands */
    for (i = 0; *complete_cmd_info[i].command != '\n'; i++)
        ;
    num_of_cmds = i;

    /* Allocate and initialize disabled array */
    CREATE(disabled_cmd, bool, num_of_cmds);
    for (i = 0; i < num_of_cmds; i++)
        disabled_cmd[i] = FALSE;
}

bool is_command_disabled(int cmd_num)
{
    if (cmd_num < 0 || cmd_num >= num_of_cmds)
        return FALSE;

    return disabled_cmd[cmd_num];
}

static void list_disabled_commands(struct char_data *ch)
{
    int i;
    bool found = FALSE;

    send_to_char(ch, "Comandos desabilitados:\r\n");
    for (i = 0; i < num_of_cmds; i++) {
        if (disabled_cmd[i]) {
            send_to_char(ch, "  %s\r\n", complete_cmd_info[i].command);
            found = TRUE;
        }
    }
    if (!found)
        send_to_char(ch, "  Nenhum comando está desabilitado.\r\n");
}

ACMD(do_disable)
{
    char arg[MAX_INPUT_LENGTH];
    int cmd_num;

    one_argument(argument, arg);

    if (!*arg) {
        list_disabled_commands(ch);
        return;
    }

    /* Find the command */
    cmd_num = find_command(arg);

    if (cmd_num < 0) {
        send_to_char(ch, "Comando '%s' não encontrado.\r\n", arg);
        return;
    }

    /* Check if trying to disable 'disable' or 'enable' */
    if (!strcmp(complete_cmd_info[cmd_num].command, "disable") ||
        !strcmp(complete_cmd_info[cmd_num].command, "enable")) {
        send_to_char(ch, "Você não pode desabilitar o comando '%s'!\r\n", complete_cmd_info[cmd_num].command);
        return;
    }

    /* Check if already disabled */
    if (disabled_cmd[cmd_num]) {
        send_to_char(ch, "O comando '%s' já está desabilitado.\r\n", complete_cmd_info[cmd_num].command);
        return;
    }

    /* Disable the command */
    disabled_cmd[cmd_num] = TRUE;
    send_to_char(ch, "Comando '%s' desabilitado com sucesso.\r\n", complete_cmd_info[cmd_num].command);
    mudlog(BRF, LVL_IMMORT, TRUE, "(GC) %s desabilitou o comando: %s", GET_NAME(ch),
           complete_cmd_info[cmd_num].command);
}

ACMD(do_enable)
{
    char arg[MAX_INPUT_LENGTH];
    int cmd_num;

    one_argument(argument, arg);

    if (!*arg) {
        list_disabled_commands(ch);
        return;
    }

    /* Find the command */
    cmd_num = find_command(arg);

    if (cmd_num < 0) {
        send_to_char(ch, "Comando '%s' não encontrado.\r\n", arg);
        return;
    }

    /* Check if not disabled */
    if (!disabled_cmd[cmd_num]) {
        send_to_char(ch, "O comando '%s' não está desabilitado.\r\n", complete_cmd_info[cmd_num].command);
        return;
    }

    /* Enable the command */
    disabled_cmd[cmd_num] = FALSE;
    send_to_char(ch, "Comando '%s' habilitado com sucesso.\r\n", complete_cmd_info[cmd_num].command);
    mudlog(BRF, LVL_IMMORT, TRUE, "(GC) %s habilitou o comando: %s", GET_NAME(ch), complete_cmd_info[cmd_num].command);
}

/* Display current emotion system configuration */
ACMD(do_emotionconfig)
{
    /* Safety check */
    if (!ch || !ch->desc) {
        return;
    }

    send_to_char(ch, "\r\n%s=== Emotion System Configuration ===%s\r\n\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));

    send_to_char(ch, "%sVisual Indicator Thresholds:%s\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Fear Display     : %d\r\n", CONFIG_EMOTION_DISPLAY_FEAR_THRESHOLD);
    send_to_char(ch, "  Anger Display    : %d\r\n", CONFIG_EMOTION_DISPLAY_ANGER_THRESHOLD);
    send_to_char(ch, "  Happiness Display: %d\r\n", CONFIG_EMOTION_DISPLAY_HAPPINESS_THRESHOLD);
    send_to_char(ch, "  Sadness Display  : %d\r\n", CONFIG_EMOTION_DISPLAY_SADNESS_THRESHOLD);
    send_to_char(ch, "  Horror Display   : %d\r\n", CONFIG_EMOTION_DISPLAY_HORROR_THRESHOLD);
    send_to_char(ch, "  Pain Display     : %d\r\n\r\n", CONFIG_EMOTION_DISPLAY_PAIN_THRESHOLD);

    send_to_char(ch, "%sCombat Flee Behavior:%s\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Fear Low/High Thresholds : %d / %d\r\n", CONFIG_EMOTION_FLEE_FEAR_LOW_THRESHOLD,
                 CONFIG_EMOTION_FLEE_FEAR_HIGH_THRESHOLD);
    send_to_char(ch, "  Fear Low/High Modifiers  : %+d%% / %+d%%\r\n", CONFIG_EMOTION_FLEE_FEAR_LOW_MODIFIER,
                 CONFIG_EMOTION_FLEE_FEAR_HIGH_MODIFIER);
    send_to_char(ch, "  Courage Low/High Thresholds: %d / %d\r\n", CONFIG_EMOTION_FLEE_COURAGE_LOW_THRESHOLD,
                 CONFIG_EMOTION_FLEE_COURAGE_HIGH_THRESHOLD);
    send_to_char(ch, "  Courage Low/High Modifiers : %+d%% / %+d%%\r\n", CONFIG_EMOTION_FLEE_COURAGE_LOW_MODIFIER,
                 CONFIG_EMOTION_FLEE_COURAGE_HIGH_MODIFIER);
    send_to_char(ch, "  Horror Threshold/Modifier  : %d / %+d%%\r\n\r\n", CONFIG_EMOTION_FLEE_HORROR_THRESHOLD,
                 CONFIG_EMOTION_FLEE_HORROR_MODIFIER);

    send_to_char(ch, "%sPain System:%s\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Damage Thresholds (%%HP): Minor:%d  Moderate:%d  Heavy:%d  Massive:%d\r\n",
                 CONFIG_EMOTION_PAIN_DAMAGE_MINOR_THRESHOLD, CONFIG_EMOTION_PAIN_DAMAGE_MODERATE_THRESHOLD,
                 CONFIG_EMOTION_PAIN_DAMAGE_HEAVY_THRESHOLD, CONFIG_EMOTION_PAIN_DAMAGE_MASSIVE_THRESHOLD);
    send_to_char(ch, "  Pain Amounts: Minor:%d-%d  Moderate:%d-%d  Heavy:%d-%d  Massive:%d-%d\r\n\r\n",
                 CONFIG_EMOTION_PAIN_MINOR_MIN, CONFIG_EMOTION_PAIN_MINOR_MAX, CONFIG_EMOTION_PAIN_MODERATE_MIN,
                 CONFIG_EMOTION_PAIN_MODERATE_MAX, CONFIG_EMOTION_PAIN_HEAVY_MIN, CONFIG_EMOTION_PAIN_HEAVY_MAX,
                 CONFIG_EMOTION_PAIN_MASSIVE_MIN, CONFIG_EMOTION_PAIN_MASSIVE_MAX);

    send_to_char(ch, "%sMemory System:%s\r\n", CCGRN(ch, C_NRM), CCNRM(ch, C_NRM));
    send_to_char(ch, "  Weights: Recent:%d  Fresh:%d  Moderate:%d  Old:%d  Ancient:%d\r\n",
                 CONFIG_EMOTION_MEMORY_WEIGHT_RECENT, CONFIG_EMOTION_MEMORY_WEIGHT_FRESH,
                 CONFIG_EMOTION_MEMORY_WEIGHT_MODERATE, CONFIG_EMOTION_MEMORY_WEIGHT_OLD,
                 CONFIG_EMOTION_MEMORY_WEIGHT_ANCIENT);
    send_to_char(ch, "  Age Thresholds (sec): Recent:%d  Fresh:%d  Moderate:%d  Old:%d\r\n",
                 CONFIG_EMOTION_MEMORY_AGE_RECENT, CONFIG_EMOTION_MEMORY_AGE_FRESH, CONFIG_EMOTION_MEMORY_AGE_MODERATE,
                 CONFIG_EMOTION_MEMORY_AGE_OLD);
    send_to_char(ch, "  Baseline Offset: %d\r\n\r\n", CONFIG_EMOTION_MEMORY_BASELINE_OFFSET);

    send_to_char(ch, "Use %scedit%s to modify these values.\r\n", CCYEL(ch, C_NRM), CCNRM(ch, C_NRM));
}

/* Export emotion configuration to file */
ACMD(do_emotionexport)
{
    FILE *fp;
    char filename[MAX_INPUT_LENGTH];
    char arg[MAX_INPUT_LENGTH];
    char safe_arg[MAX_INPUT_LENGTH];
    time_t now = time(0);
    int i;

    /* Safety checks */
    if (!ch || !ch->desc) {
        return;
    }

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Usage: emotionexport <filename>\r\n");
        return;
    }

    /* Sanitize filename - only allow alphanumeric, underscore, and hyphen */
    for (i = 0; arg[i] && i < MAX_INPUT_LENGTH - 1; i++) {
        if (!isalnum(arg[i]) && arg[i] != '_' && arg[i] != '-') {
            send_to_char(ch, "Invalid filename. Use only letters, numbers, underscore, and hyphen.\r\n");
            return;
        }
        safe_arg[i] = arg[i];
    }
    safe_arg[i] = '\0';

    /* Check for empty sanitized name */
    if (!*safe_arg) {
        send_to_char(ch, "Invalid filename.\r\n");
        return;
    }

    snprintf(filename, sizeof(filename), "lib/misc/emotion_%s.cfg", safe_arg);

    if (!(fp = fopen(filename, "w"))) {
        send_to_char(ch, "Could not create file '%s'.\r\n", filename);
        mudlog(BRF, LVL_IMMORT, TRUE, "SYSERR: %s failed to export emotion config to %s", GET_NAME(ch), filename);
        return;
    }

    fprintf(fp, "# Emotion System Configuration Export\n");
    fprintf(fp, "# Exported by: %s\n", GET_NAME(ch));
    fprintf(fp, "# Date: %s\n", ctime(&now));
    fprintf(fp, "\n# Visual Indicator Thresholds\n");
    fprintf(fp, "display_fear_threshold=%d\n", CONFIG_EMOTION_DISPLAY_FEAR_THRESHOLD);
    fprintf(fp, "display_anger_threshold=%d\n", CONFIG_EMOTION_DISPLAY_ANGER_THRESHOLD);
    fprintf(fp, "display_happiness_threshold=%d\n", CONFIG_EMOTION_DISPLAY_HAPPINESS_THRESHOLD);
    fprintf(fp, "display_sadness_threshold=%d\n", CONFIG_EMOTION_DISPLAY_SADNESS_THRESHOLD);
    fprintf(fp, "display_horror_threshold=%d\n", CONFIG_EMOTION_DISPLAY_HORROR_THRESHOLD);
    fprintf(fp, "display_pain_threshold=%d\n", CONFIG_EMOTION_DISPLAY_PAIN_THRESHOLD);

    fprintf(fp, "\n# Combat Flee Behavior Thresholds\n");
    fprintf(fp, "flee_fear_low_threshold=%d\n", CONFIG_EMOTION_FLEE_FEAR_LOW_THRESHOLD);
    fprintf(fp, "flee_fear_high_threshold=%d\n", CONFIG_EMOTION_FLEE_FEAR_HIGH_THRESHOLD);
    fprintf(fp, "flee_courage_low_threshold=%d\n", CONFIG_EMOTION_FLEE_COURAGE_LOW_THRESHOLD);
    fprintf(fp, "flee_courage_high_threshold=%d\n", CONFIG_EMOTION_FLEE_COURAGE_HIGH_THRESHOLD);
    fprintf(fp, "flee_horror_threshold=%d\n", CONFIG_EMOTION_FLEE_HORROR_THRESHOLD);

    fprintf(fp, "\n# Combat Flee Behavior Modifiers\n");
    fprintf(fp, "flee_fear_low_modifier=%d\n", CONFIG_EMOTION_FLEE_FEAR_LOW_MODIFIER);
    fprintf(fp, "flee_fear_high_modifier=%d\n", CONFIG_EMOTION_FLEE_FEAR_HIGH_MODIFIER);
    fprintf(fp, "flee_courage_low_modifier=%d\n", CONFIG_EMOTION_FLEE_COURAGE_LOW_MODIFIER);
    fprintf(fp, "flee_courage_high_modifier=%d\n", CONFIG_EMOTION_FLEE_COURAGE_HIGH_MODIFIER);
    fprintf(fp, "flee_horror_modifier=%d\n", CONFIG_EMOTION_FLEE_HORROR_MODIFIER);

    fprintf(fp, "\n# Pain System Damage Thresholds\n");
    fprintf(fp, "pain_damage_minor_threshold=%d\n", CONFIG_EMOTION_PAIN_DAMAGE_MINOR_THRESHOLD);
    fprintf(fp, "pain_damage_moderate_threshold=%d\n", CONFIG_EMOTION_PAIN_DAMAGE_MODERATE_THRESHOLD);
    fprintf(fp, "pain_damage_heavy_threshold=%d\n", CONFIG_EMOTION_PAIN_DAMAGE_HEAVY_THRESHOLD);
    fprintf(fp, "pain_damage_massive_threshold=%d\n", CONFIG_EMOTION_PAIN_DAMAGE_MASSIVE_THRESHOLD);

    fprintf(fp, "\n# Pain System Pain Amounts\n");
    fprintf(fp, "pain_minor_min=%d\n", CONFIG_EMOTION_PAIN_MINOR_MIN);
    fprintf(fp, "pain_minor_max=%d\n", CONFIG_EMOTION_PAIN_MINOR_MAX);
    fprintf(fp, "pain_moderate_min=%d\n", CONFIG_EMOTION_PAIN_MODERATE_MIN);
    fprintf(fp, "pain_moderate_max=%d\n", CONFIG_EMOTION_PAIN_MODERATE_MAX);
    fprintf(fp, "pain_heavy_min=%d\n", CONFIG_EMOTION_PAIN_HEAVY_MIN);
    fprintf(fp, "pain_heavy_max=%d\n", CONFIG_EMOTION_PAIN_HEAVY_MAX);
    fprintf(fp, "pain_massive_min=%d\n", CONFIG_EMOTION_PAIN_MASSIVE_MIN);
    fprintf(fp, "pain_massive_max=%d\n", CONFIG_EMOTION_PAIN_MASSIVE_MAX);

    fprintf(fp, "\n# Memory System Weights\n");
    fprintf(fp, "memory_weight_recent=%d\n", CONFIG_EMOTION_MEMORY_WEIGHT_RECENT);
    fprintf(fp, "memory_weight_fresh=%d\n", CONFIG_EMOTION_MEMORY_WEIGHT_FRESH);
    fprintf(fp, "memory_weight_moderate=%d\n", CONFIG_EMOTION_MEMORY_WEIGHT_MODERATE);
    fprintf(fp, "memory_weight_old=%d\n", CONFIG_EMOTION_MEMORY_WEIGHT_OLD);
    fprintf(fp, "memory_weight_ancient=%d\n", CONFIG_EMOTION_MEMORY_WEIGHT_ANCIENT);

    fprintf(fp, "\n# Memory System Age Thresholds\n");
    fprintf(fp, "memory_age_recent=%d\n", CONFIG_EMOTION_MEMORY_AGE_RECENT);
    fprintf(fp, "memory_age_fresh=%d\n", CONFIG_EMOTION_MEMORY_AGE_FRESH);
    fprintf(fp, "memory_age_moderate=%d\n", CONFIG_EMOTION_MEMORY_AGE_MODERATE);
    fprintf(fp, "memory_age_old=%d\n", CONFIG_EMOTION_MEMORY_AGE_OLD);

    fprintf(fp, "\n# Memory System Baseline\n");
    fprintf(fp, "memory_baseline_offset=%d\n", CONFIG_EMOTION_MEMORY_BASELINE_OFFSET);

    fclose(fp);

    send_to_char(ch, "Emotion configuration exported to: %s\r\n", filename);
    mudlog(BRF, LVL_IMMORT, TRUE, "(GC) %s exported emotion config to %s", GET_NAME(ch), filename);
}

/* Import emotion configuration from file */
ACMD(do_emotionimport)
{
    FILE *fp;
    char filename[MAX_INPUT_LENGTH];
    char arg[MAX_INPUT_LENGTH];
    char safe_arg[MAX_INPUT_LENGTH];
    char line[256], key[128], value[128];
    int imported = 0;
    int i;

    /* Safety checks */
    if (!ch || !ch->desc) {
        return;
    }

    one_argument(argument, arg);

    if (!*arg) {
        send_to_char(ch, "Usage: emotionimport <filename>\r\n");
        return;
    }

    /* Sanitize filename - only allow alphanumeric, underscore, and hyphen */
    for (i = 0; arg[i] && i < MAX_INPUT_LENGTH - 1; i++) {
        if (!isalnum(arg[i]) && arg[i] != '_' && arg[i] != '-') {
            send_to_char(ch, "Invalid filename. Use only letters, numbers, underscore, and hyphen.\r\n");
            return;
        }
        safe_arg[i] = arg[i];
    }
    safe_arg[i] = '\0';

    /* Check for empty sanitized name */
    if (!*safe_arg) {
        send_to_char(ch, "Invalid filename.\r\n");
        return;
    }

    snprintf(filename, sizeof(filename), "lib/misc/emotion_%s.cfg", safe_arg);

    if (!(fp = fopen(filename, "r"))) {
        send_to_char(ch, "Could not open file '%s'.\r\n", filename);
        return;
    }

    send_to_char(ch, "Importing emotion configuration from: %s\r\n", filename);

    while (fgets(line, sizeof(line), fp)) {
        /* Skip comments and empty lines */
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r')
            continue;

        /* Parse key=value */
        if (sscanf(line, "%127[^=]=%127s", key, value) == 2) {
            int val = atoi(value);

            /* Display thresholds */
            if (!strcmp(key, "display_fear_threshold"))
                CONFIG_EMOTION_DISPLAY_FEAR_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "display_anger_threshold"))
                CONFIG_EMOTION_DISPLAY_ANGER_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "display_happiness_threshold"))
                CONFIG_EMOTION_DISPLAY_HAPPINESS_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "display_sadness_threshold"))
                CONFIG_EMOTION_DISPLAY_SADNESS_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "display_horror_threshold"))
                CONFIG_EMOTION_DISPLAY_HORROR_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "display_pain_threshold"))
                CONFIG_EMOTION_DISPLAY_PAIN_THRESHOLD = LIMIT(val, 0, 100);

            /* Flee thresholds */
            else if (!strcmp(key, "flee_fear_low_threshold"))
                CONFIG_EMOTION_FLEE_FEAR_LOW_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "flee_fear_high_threshold"))
                CONFIG_EMOTION_FLEE_FEAR_HIGH_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "flee_courage_low_threshold"))
                CONFIG_EMOTION_FLEE_COURAGE_LOW_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "flee_courage_high_threshold"))
                CONFIG_EMOTION_FLEE_COURAGE_HIGH_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "flee_horror_threshold"))
                CONFIG_EMOTION_FLEE_HORROR_THRESHOLD = LIMIT(val, 0, 100);

            /* Flee modifiers */
            else if (!strcmp(key, "flee_fear_low_modifier"))
                CONFIG_EMOTION_FLEE_FEAR_LOW_MODIFIER = LIMIT(val, -100, 100);
            else if (!strcmp(key, "flee_fear_high_modifier"))
                CONFIG_EMOTION_FLEE_FEAR_HIGH_MODIFIER = LIMIT(val, -100, 100);
            else if (!strcmp(key, "flee_courage_low_modifier"))
                CONFIG_EMOTION_FLEE_COURAGE_LOW_MODIFIER = LIMIT(val, -100, 100);
            else if (!strcmp(key, "flee_courage_high_modifier"))
                CONFIG_EMOTION_FLEE_COURAGE_HIGH_MODIFIER = LIMIT(val, -100, 100);
            else if (!strcmp(key, "flee_horror_modifier"))
                CONFIG_EMOTION_FLEE_HORROR_MODIFIER = LIMIT(val, -100, 100);

            /* Pain thresholds */
            else if (!strcmp(key, "pain_damage_minor_threshold"))
                CONFIG_EMOTION_PAIN_DAMAGE_MINOR_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_damage_moderate_threshold"))
                CONFIG_EMOTION_PAIN_DAMAGE_MODERATE_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_damage_heavy_threshold"))
                CONFIG_EMOTION_PAIN_DAMAGE_HEAVY_THRESHOLD = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_damage_massive_threshold"))
                CONFIG_EMOTION_PAIN_DAMAGE_MASSIVE_THRESHOLD = LIMIT(val, 0, 100);

            /* Pain amounts */
            else if (!strcmp(key, "pain_minor_min"))
                CONFIG_EMOTION_PAIN_MINOR_MIN = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_minor_max"))
                CONFIG_EMOTION_PAIN_MINOR_MAX = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_moderate_min"))
                CONFIG_EMOTION_PAIN_MODERATE_MIN = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_moderate_max"))
                CONFIG_EMOTION_PAIN_MODERATE_MAX = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_heavy_min"))
                CONFIG_EMOTION_PAIN_HEAVY_MIN = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_heavy_max"))
                CONFIG_EMOTION_PAIN_HEAVY_MAX = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_massive_min"))
                CONFIG_EMOTION_PAIN_MASSIVE_MIN = LIMIT(val, 0, 100);
            else if (!strcmp(key, "pain_massive_max"))
                CONFIG_EMOTION_PAIN_MASSIVE_MAX = LIMIT(val, 0, 100);

            /* Memory weights */
            else if (!strcmp(key, "memory_weight_recent"))
                CONFIG_EMOTION_MEMORY_WEIGHT_RECENT = LIMIT(val, 1, 10);
            else if (!strcmp(key, "memory_weight_fresh"))
                CONFIG_EMOTION_MEMORY_WEIGHT_FRESH = LIMIT(val, 1, 10);
            else if (!strcmp(key, "memory_weight_moderate"))
                CONFIG_EMOTION_MEMORY_WEIGHT_MODERATE = LIMIT(val, 1, 10);
            else if (!strcmp(key, "memory_weight_old"))
                CONFIG_EMOTION_MEMORY_WEIGHT_OLD = LIMIT(val, 1, 10);
            else if (!strcmp(key, "memory_weight_ancient"))
                CONFIG_EMOTION_MEMORY_WEIGHT_ANCIENT = LIMIT(val, 1, 10);

            /* Memory ages */
            else if (!strcmp(key, "memory_age_recent"))
                CONFIG_EMOTION_MEMORY_AGE_RECENT = MAX(val, 1);
            else if (!strcmp(key, "memory_age_fresh"))
                CONFIG_EMOTION_MEMORY_AGE_FRESH = MAX(val, 1);
            else if (!strcmp(key, "memory_age_moderate"))
                CONFIG_EMOTION_MEMORY_AGE_MODERATE = MAX(val, 1);
            else if (!strcmp(key, "memory_age_old"))
                CONFIG_EMOTION_MEMORY_AGE_OLD = MAX(val, 1);

            /* Memory baseline */
            else if (!strcmp(key, "memory_baseline_offset"))
                CONFIG_EMOTION_MEMORY_BASELINE_OFFSET = LIMIT(val, 0, 100);
            else
                continue; /* Unknown key, skip */

            imported++;
        }
    }

    fclose(fp);

    send_to_char(ch, "Import complete. %d values loaded.\r\n", imported);
    send_to_char(ch, "Use 'cedit' and save to persist these changes.\r\n");
    mudlog(BRF, LVL_IMMORT, TRUE, "(GC) %s imported emotion config from %s (%d values)", GET_NAME(ch), filename,
           imported);
}
