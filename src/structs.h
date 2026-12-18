/**
 * @file structs.h
 * Core structures used within the core mud code.
 *
 * Part of the core tbaMUD source code distribution, which is a derivative
 * of, and continuation of, CircleMUD.
 *
 * All rights reserved.  See license for complete information.
 * Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University
 * CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.
 */
#ifndef _STRUCTS_H_
#define _STRUCTS_H_

#include "protocol.h" /* Kavir Plugin*/
#include "lists.h"

/** If you want equipment to be automatically equipped to the same place
 * it was when players rented, set the define below to 1 because
 * TRUE/FALSE aren't defined yet. */
#define USE_AUTOEQ 1

/* preamble */
/** As of bpl20, it should be safe to use unsigned data types for the various
 * virtual and real number data types.  There really isn't a reason to use
 * signed anymore so use the unsigned types and get 65,535 objects instead of
 * 32,768. NOTE: This will likely be unconditionally unsigned later.
 * 0 = use signed indexes; 1 = use unsigned indexes */
#define CIRCLE_UNSIGNED_INDEX 1

#if CIRCLE_UNSIGNED_INDEX
#    define IDXTYPE ush_int       /**< Index types are unsigned short ints */
#    define IDXTYPE_MAX USHRT_MAX /**< Used for compatibility checks. */
#    define IDXTYPE_MIN 0         /**< Used for compatibility checks. */
#    define NOWHERE ((IDXTYPE)~0) /**< Sets to ush_int_MAX, or 65,535 */
#    define NOTHING ((IDXTYPE)~0) /**< Sets to ush_int_MAX, or 65,535 */
#    define NOBODY ((IDXTYPE)~0)  /**< Sets to ush_int_MAX, or 65,535 */
#    define NOFLAG ((IDXTYPE)~0)  /**< Sets to ush_int_MAX, or 65,535 */
#else
#    define IDXTYPE sh_int          /**< Index types are unsigned short ints */
#    define IDXTYPE_MAX SHRT_MAX    /**< Used for compatibility checks. */
#    define IDXTYPE_MIN SHRT_MIN    /**< Used for compatibility checks. */
#    define NOWHERE ((IDXTYPE) - 1) /**< nil reference for rooms */
#    define NOTHING ((IDXTYPE) - 1) /**< nil reference for objects */
#    define NOBODY ((IDXTYPE) - 1)  /**< nil reference for mobiles  */
#    define NOFLAG ((IDXTYPE) - 1)  /**< nil reference for flags   */
#endif

/** Function macro for the mob, obj and room special functions */
#define SPECIAL(name) int(name)(struct char_data * ch, void *me, int cmd, char *argument)

/* room-related defines */
/* The cardinal directions: used as index to room_data.dir_option[] */
#define NORTH 0     /**< The direction north */
#define EAST 1      /**< The direction east */
#define SOUTH 2     /**< The direction south */
#define WEST 3      /**< The direction west */
#define UP 4        /**< The direction up */
#define DOWN 5      /**< The direction down */
#define NORTHWEST 6 /**< The direction north-west */
#define NORTHEAST 7 /**< The direction north-east */
#define SOUTHEAST 8 /**< The direction south-east */
#define SOUTHWEST 9 /**< The direction south-west */
/** Total number of directions available to move in. BEFORE CHANGING THIS, make
 * sure you change every other direction and movement based item that this will
 * impact. */

#define NUM_OF_DIRS 10

/* Room flags: used in room_data.room_flags */
/* WARNING: In the world files, NEVER set the bits marked "R" ("Reserved") */
#define ROOM_DARK 0       /**< Dark room, light needed to see */
#define ROOM_DEATH 1      /**< Death trap, instant death */
#define ROOM_NOMOB 2      /**< MOBs not allowed in room */
#define ROOM_INDOORS 3    /**< Indoors, no weather */
#define ROOM_PEACEFUL 4   /**< Violence not allowed	*/
#define ROOM_SOUNDPROOF 5 /**< Shouts, gossip blocked */
#define ROOM_NOTRACK 6    /**< Track won't go through */
#define ROOM_NOMAGIC 7    /**< Magic not allowed */
#define ROOM_TUNNEL 8     /**< Room for only 1 pers	*/
#define ROOM_PRIVATE 9    /**< Can't teleport in */
#define ROOM_JAIL 10
#define ROOM_HOUSE 11       /**< (R) Room is a house */
#define ROOM_HOUSE_CRASH 12 /**< (R) House needs saving */
#define ROOM_ARENA 13
#define ROOM_ATRIUM 14   /**< (R) The door to a house */
#define ROOM_BFS_MARK 15 /**< (R) breath-first srch mrk */
#define ROOM_HIGH 16
#define ROOM_NO_MOUNT 17
#define ROOM_NO_FLY 18
#define ROOM_HEAL 19
#define ROOM_FROZEN 20
#define ROOM_BROADCAST 21
#define ROOM_OLC 22      /**< (R) Modifyable/!compress */
#define ROOM_WORLDMAP 23 /**< World-map style maps here */
#define ROOM_GODROOM 24  /**< LVL_GOD+ only allowed */
/** The total number of Room Flags */
#define NUM_ROOM_FLAGS 25

/* Zone info: Used in zone_data.zone_flags */
#define ZONE_CLOSED 0   /**< Zone is closed - players cannot enter */
#define ZONE_NOASTRAL 1 /**< No teleportation magic will work to or from this zone - ISOLATED*/
#define ZONE_NORECALL 2
#define ZONE_NOSUMMON 3
#define ZONE_NOLOAD 4
#define ZONE_SEPARATED 5 /* compatibility */
#define ZONE_CLIMA 6
#define ZONE_NOIMMORT 7  /**< Immortals (below LVL_GRGOD) cannot enter this zone */
#define ZONE_QUEST 8     /**< This zone is a quest zone (not implemented) */
#define ZONE_GRID 9      /**< Zone is 'on the grid', connected, show on 'areas' */
#define ZONE_NOBUILD 10  /**< Building is not allowed in the zone */
#define ZONE_WORLDMAP 11 /**< Whole zone uses the WORLDMAP by default */
/** The total number of Zone Flags */
#define NUM_ZONE_FLAGS 12

/* Exit info: used in room_data.dir_option.exit_info */
#define EX_ISDOOR (1 << 0)     /**< Exit is a door */
#define EX_PICKPROOF (1 << 1)  /**< Lock can't be picked */
#define EX_GHOSTPROOF (1 << 2) /**< Lock IS GHOSTPROOF */
#define EX_HIDDEN (1 << 3)     /**< Exit is hidden, secret */
#define EX_CLIMBUP (1 << 4)
#define EX_CLIMBDOWN (1 << 5)
#define EX_KNOCK (1 << 6)   /**< Lock can be knocked */
#define EX_DNOPEN (1 << 7)  /**< Exit can't be opened*/
#define EX_DNCLOSE (1 << 8) /**< Exit can't be opened*/
#define EX_JAMMED (1 << 9)  /**< Lock is jammed (temporary) */
#define EX_CLOSED (1 << 14) /**< The door is closed */
#define EX_LOCKED (1 << 15) /**< The door is locked */

/* Sector types: used in room_data.sector_type */
#define SECT_INSIDE 0       /**< Indoors, connected to SECT macro. */
#define SECT_CITY 1         /**< In a city			*/
#define SECT_FIELD 2        /**< In a field		*/
#define SECT_FOREST 3       /**< In a forest		*/
#define SECT_HILLS 4        /**< In the hills		*/
#define SECT_MOUNTAIN 5     /**< On a mountain		*/
#define SECT_WATER_SWIM 6   /**< Swimmable water		*/
#define SECT_WATER_NOSWIM 7 /**< Water - need a boat	*/
#define SECT_UNDERWATER 8   /**< Underwater		*/
#define SECT_FLYING 9       /**< Flying			*/
#define SECT_CLIMBING 10    /**< Climbing			*/
#define SECT_AIR_FLOW 11    /**< Flying			*/
#define SECT_QUICKSAND 12   /**< Areia Movedica			*/
#define SECT_LAVA 13        /**< lava			*/
#define SECT_ICE 14         /**< gelo			*/
#define SECT_DESERT 15      /**< deserto		*/
#define SECT_ROAD 16        /**< estrada		*/
/** The total number of room Sector Types */
#define NUM_ROOM_SECTORS 17

/* char and mob-related defines */

/* History */
#define HIST_ALL 0     /**< Index to history of all channels */
#define HIST_SAY 1     /**< Index to history of all 'say' */
#define HIST_GOSSIP 2  /**< Index to history of all 'gossip' */
#define HIST_WIZNET 3  /**< Index to history of all 'wiznet' */
#define HIST_TELL 4    /**< Index to history of all 'tell' */
#define HIST_SHOUT 5   /**< Index to history of all 'shout' */
#define HIST_GRATS 6   /**< Index to history of all 'grats' */
#define HIST_PRAY 7    /**< Index to history of all 'pray' */
#define HIST_AUCTION 8 /**< Index to history of all 'auction' */
#define HIST_HOLLER 9  /**< Index to history of all 'holler' */
#define HIST_GROUP 10

#define NUM_HIST 11 /**< Total number of history indexes */

#define HISTORY_SIZE 5 /**< Number of last commands kept in each history */

/* Group Defines */
#define GROUP_OPEN (1 << 0) /**< Group is open for members */
#define GROUP_ANON (1 << 1) /**< Group is Anonymous */
#define GROUP_NPC (1 << 2)  /**< Group created by NPC and thus not listed */

/* PC classes */
#define CLASS_UNDEFINED (-1) /**< PC Class undefined */
#define CLASS_MAGIC_USER 0   /**< PC Class Magic User */
#define CLASS_CLERIC 1       /**< PC Class Cleric */
#define CLASS_THIEF 2        /**< PC Class Thief */
#define CLASS_WARRIOR 3      /**< PC Class Warrior */
#define CLASS_DRUID 4
#define CLASS_BARD 5
#define CLASS_RANGER 6
/** Total number of available PC Classes */
#define NUM_CLASSES 7

/* NPC classes */
#define CLASS_OTHER 0    /**< NPC Class Other (or undefined) */
#define CLASS_UNDEAD 1   /**< NPC Class Undead */
#define CLASS_HUMANOID 2 /**< NPC Class Humanoid */
#define CLASS_ANIMAL 3   /**< NPC Class Animal */
#define CLASS_DRAGON 4   /**< NPC Class Dragon */
#define CLASS_GIANT 5    /**< NPC Class Giant */
#define CLASS_MOBWARRIOR 6

/* Sex */
#define SEX_NEUTRAL 0 /**< Neutral Sex (Hermaphrodite) */
#define SEX_MALE 1    /**< Male Sex (XY Chromosome) */
#define SEX_FEMALE 2  /**< Female Sex (XX Chromosome) */
/** Total number of Genders */
#define NUM_GENDERS 3

/* Positions */
#define POS_DEAD 0      /**< Position = dead */
#define POS_MORTALLYW 1 /**< Position = mortally wounded */
#define POS_INCAP 2     /**< Position = incapacitated */
#define POS_STUNNED 3   /**< Position = stunned	*/
#define POS_MEDITING 4  /**< Position = stunned	*/
#define POS_SLEEPING 5  /**< Position = sleeping */
#define POS_RESTING 6   /**< Position = resting	*/
#define POS_SITTING 7   /**< Position = sitting	*/
#define POS_FIGHTING 8  /**< Position = fighting */
#define POS_STANDING 9  /**< Position = standing */

/** Total number of positions. */
#define NUM_POSITIONS 10

/* Player flags: used by char_data.char_specials.act */
#define PLR_KILLER 0      /**< Player is a player-killer */
#define PLR_THIEF 1       /**< Player is a player-thief */
#define PLR_FROZEN 2      /**< Player is frozen */
#define PLR_DONTSET 3     /**< Don't EVER set (ISNPC bit, set by mud) */
#define PLR_WRITING 4     /**< Player writing (board/mail/olc) */
#define PLR_MAILING 5     /**< Player is writing mail */
#define PLR_CRASH 6       /**< Player needs to be crash-saved */
#define PLR_SITEOK 7      /**< Player has been site-cleared */
#define PLR_NOSHOUT 8     /**< Player not allowed to shout/goss */
#define PLR_NOTITLE 9     /**< Player not allowed to set title */
#define PLR_DELETED 10    /**< Player deleted - space reusable */
#define PLR_LOADROOM 11   /**< Player uses nonstandard loadroom */
#define PLR_NOWIZLIST 12  /**< Player shouldn't be on wizlist */
#define PLR_NODELETE 13   /**< Player shouldn't be deleted */
#define PLR_INVSTART 14   /**< Player should enter game wizinvis */
#define PLR_CRYO 15       /**< Player is cryo-saved (purge prog) */
#define PLR_NOTDEADYET 16 /**< (R) Player being extracted */
#define PLR_BUG 17        /**< Player is writing a bug */
#define PLR_IDEA 18       /**< Player is writing an idea */
#define PLR_TYPO 19       /**< Player is writing a typo */
#define PLR_HTHIEF 20     /**< Player is a hidden thief */
#define PLR_JAILED 21     /**< Player is jailed */
#define PLR_TRNS 22       /**< Player transcended */
#define PLR_HERETIC 23    /* Player can't pray */
#define PLR_GHOST 24      /* Player is a ghost */
#define PLR_AI 25         /**< Character is controlled by an AI agent (via AI bridge) */

/* Mobile flags: used by char_data.char_specials.act */
#define MOB_SPEC 0      /**< Mob has a callable spec-proc */
#define MOB_SENTINEL 1  /**< Mob should not move */
#define MOB_SCAVENGER 2 /**< Mob picks up stuff on the ground */
#define MOB_NO_POISON 3
#define MOB_AWARE 4         /**< Mob can't be backstabbed */
#define MOB_AGGRESSIVE 5    /**< Mob auto-attacks everybody nearby */
#define MOB_STAY_ZONE 6     /**< Mob shouldn't wander out of zone */
#define MOB_WIMPY 7         /**< Mob flees if severely injured */
#define MOB_AGGR_EVIL 8     /**< Auto-attack any evil PC's */
#define MOB_AGGR_GOOD 9     /**< Auto-attack any good PC's */
#define MOB_AGGR_NEUTRAL 10 /**< Auto-attack any neutral PC's */
#define MOB_MEMORY 11       /**< remember attackers if attacked */
#define MOB_HELPER 12       /**< attack PCs fighting other NPCs */
#define MOB_NOCHARM 13      /**< Mob can't be charmed */
#define MOB_NOSUMMON 14     /**< Mob can't be summoned */
#define MOB_NOSLEEP 15      /**< Mob can't be slept */
#define MOB_NOBASH 16       /**< Mob can't be bashed (e.g. trees) */
#define MOB_NOBLIND 17      /**< Mob can't be blinded */
#define MOB_MOUNTABLE 18
#define MOB_CAN_FLY 19
#define MOB_NOKILL 20         /**< Mob can't be attacked */
#define MOB_ISNPC 21          /**< (R) Automatically set on all Mobs */
#define MOB_NOTDEADYET 22     /**< (R) Mob being extracted */
#define MOB_BRAVE 23          /**< Fight until death */
#define MOB_SHADOWTIMELINE 24 /**< Mob uses Shadow Timeline for decision-making */

#define NUM_MOB_FLAGS 25

/* Preference flags: used by char_data.player_specials.pref */
#define PRF_BRIEF 0       /**< Room descs won't normally be shown */
#define PRF_COMPACT 1     /**< No extra CRLF pair before prompts */
#define PRF_NOSHOUT 2     /**< Can't hear shouts */
#define PRF_NOTELL 3      /**< Can't receive tells */
#define PRF_DISPHP 4      /**< Display hit points in prompt */
#define PRF_DISPMANA 5    /**< Display mana points in prompt */
#define PRF_DISPMOVE 6    /**< Display move points in prompt */
#define PRF_AUTOEXIT 7    /**< Display exits in a room */
#define PRF_NOHASSLE 8    /**< Aggr mobs won't attack */
#define PRF_QUEST 9       /**< On quest */
#define PRF_SUMMONABLE 10 /**< Can be summoned */
#define PRF_NOREPEAT 11   /**< No repetition of comm commands */
#define PRF_HOLYLIGHT 12  /**< Can see in dark */
#define PRF_COLOR_1 13    /**< Color (low bit) */
#define PRF_COLOR_2 14    /**< Color (high bit) */
#define PRF_NOWIZ 15      /**< Can't hear wizline */
#define PRF_LOG1 16       /**< On-line System Log (low bit) */
#define PRF_LOG2 17       /**< On-line System Log (high bit) */
#define PRF_NOAUCT 18     /**< Can't hear auction channel */
#define PRF_NOGOSS 19     /**< Can't hear gossip channel */
#define PRF_NOGRATZ 20    /**< Can't hear grats channel */
#define PRF_SHOWVNUMS 21  /**< Can see VNUMs */
#define PRF_DISPAUTO 22   /**< Show prompt HP, MP, MV when < 25% */
#define PRF_CLS 23        /**< Clear screen in OLC */
#define PRF_BUILDWALK 24  /**< Build new rooms while walking */
#define PRF_AFK 25        /**< AFK flag */
#define PRF_AUTOLOOT 26   /**< Loot everything from a corpse */
#define PRF_AUTOGOLD 27   /**< Loot gold from a corpse */
#define PRF_AUTOSPLIT 28  /**< Split gold with group */
#define PRF_AUTOSAC 29    /**< Sacrifice a corpse */
#define PRF_AUTOASSIST 30 /**< Auto-assist toggle */
#define PRF_AUTOMAP 31    /**< Show map at the side of room descs */
#define PRF_AUTOKEY 32    /**< Automatically unlock locked doors when opening */
#define PRF_AUTODOOR 33   /**< Use the next available door */
#define PRF_ZONERESETS 34
#define PRF_HITBAR 35
#define PRF_AUTOTITLE 36
#define PRF_NOCLAN 37       /**< Can't hear gossip channel */
#define PRF_MCCP 38         /**< Auto MCCP compression (MCCP3 > MCCP2) */
#define PRF_AUTOSIZE 39     /**< Auto NAWS terminal size configuration */
#define PRF_VERBOSE 40      /**< Listings like where are more verbose */
#define PRF_VIEWDAMAGE 41   /**< Display damage values after attack messages */
#define PRF_DISPEMOTE 42    /**< Display mob emotion indicators in room descriptions */
#define PRF_AUTOEXAM 43     /**< Automatically examine corpses after killing */
#define PRF_HOUSE_ALTINV 44 /**< Alternate house inventory display */
#define PRF_AUTOARROW 45    /**< Auto-equip arrows from inventory when quiver is empty */

/** Total number of available PRF flags */
#define NUM_PRF_FLAGS 46

/* Affect bits: used in char_data.char_specials.saved.affected_by */
/* WARNING: In the world files, NEVER set the bits marked "R" ("Reserved") */
#define AFF_DONTUSE 0       /**< DON'T USE! This allows 0 to mean "no bits set" in the database  */
#define AFF_BLIND 1         /**< (R) Char is blind */
#define AFF_INVISIBLE 2     /**< Char is invisible */
#define AFF_DETECT_ALIGN 3  /**< Char is sensitive to align */
#define AFF_DETECT_INVIS 4  /**< Char can see invis chars */
#define AFF_DETECT_MAGIC 5  /**< Char is sensitive to magic */
#define AFF_SENSE_LIFE 6    /**< Char can sense hidden life */
#define AFF_WATERWALK 7     /**< Char can walk on water */
#define AFF_SANCTUARY 8     /**< Char protected by sanct */
#define AFF_UNUSED 9        /**< (R) Char is grouped */
#define AFF_CURSE 10        /**< Char is cursed */
#define AFF_INFRAVISION 11  /**< Char can see in dark */
#define AFF_POISON 12       /**< (R) Char is poisoned */
#define AFF_PROTECT_EVIL 13 /**< Char protected from evil */
#define AFF_PROTECT_GOOD 14 /**< Char protected from good */
#define AFF_SLEEP 15        /**< (R) Char magically asleep */
#define AFF_NOTRACK 16      /**< Char can't be tracked */
#define AFF_STONESKIN 17
#define AFF_FIRESHIELD 18
#define AFF_SNEAK 19 /**< Char can move quietly */
#define AFF_HIDE 20  /**< Char is hidden */
#define AFF_TALKDEAD 21
#define AFF_CHARM 22  /**< Char is charmed */
#define AFF_FLYING 23 /**< Char is Flying" **/
#define AFF_BREATH 24 /**< Char  can breathe underwater */
#define AFF_PARALIZE 25
#define AFF_LIGHT 26
#define AFF_FIREFLIES 27
#define AFF_STINGING 28
#define AFF_THISTLECOAT 29
#define AFF_SOUNDBARRIER 30
#define AFF_ADAGIO 31
#define AFF_ALLEGRO 32
#define AFF_GLOOMSHIELD 33
#define AFF_PROTECT 34 /**< Char protected from spell */
#define AFF_WINDWALL 35
/* Aura shield affect flags for elemental damage reflection */
#define AFF_WATERSHIELD 36     /**< Water aura - damage reflection */
#define AFF_ROCKSHIELD 37      /**< Rock/Earth aura - damage reflection */
#define AFF_POISONSHIELD 38    /**< Poison aura - damage reflection */
#define AFF_LIGHTNINGSHIELD 39 /**< Lightning aura - damage reflection */
#define AFF_ICESHIELD 40       /**< Ice/Cold aura - damage reflection */
#define AFF_ACIDSHIELD 41      /**< Acid aura - damage reflection */
#define AFF_MINDSHIELD 42      /**< Mental aura - damage reflection */
#define AFF_FORCESHIELD 43     /**< Physical/Force aura - damage reflection */
/* Elemental debuff affect flags from aura special effects */
#define AFF_BURNING 44   /**< On fire - takes fire damage over time */
#define AFF_SOAKED 45    /**< Wet/Soaked - reduced dexterity */
#define AFF_CHILLED 46   /**< Chilled by ice - reduced hitroll and movement */
#define AFF_CORRODED 47  /**< Corroded by acid - reduced AC */
#define AFF_CONFUSED 48  /**< Mentally confused - reduced wisdom */
#define AFF_STAGGERED 49 /**< Knocked off balance - reduced movement */
#define AFF_DISGUISE 50  /**< Thief disguise - mimicking a mob */

/** Total number of affect flags */
#define NUM_AFF_FLAGS 51

/* Modes of connectedness: used by descriptor_data.state 		*/
#define CON_PLAYING 0       /**< Playing - Nominal state 		*/
#define CON_CLOSE 1         /**< User disconnect, remove character.	*/
#define CON_GET_NAME 2      /**< Login with name */
#define CON_NAME_CNFRM 3    /**< New character, confirm name */
#define CON_PASSWORD 4      /**< Login with password */
#define CON_NEWPASSWD 5     /**< New character, create password */
#define CON_CNFPASSWD 6     /**< New character, confirm password */
#define CON_QSEX 7          /**< Choose character sex */
#define CON_QCLASS 8        /**< Choose character class */
#define CON_RMOTD 9         /**< Reading the message of the day */
#define CON_MENU 10         /**< At the main menu */
#define CON_PLR_DESC 11     /**< Enter a new character description prompt */
#define CON_CHPWD_GETOLD 12 /**< Changing passwd: Get old		*/
#define CON_CHPWD_GETNEW 13 /**< Changing passwd: Get new */
#define CON_CHPWD_VRFY 14   /**< Changing passwd: Verify new password */
#define CON_DELCNF1 15      /**< Character Delete: Confirmation 1		*/
#define CON_DELCNF2 16      /**< Character Delete: Confirmation 2		*/
#define CON_DISCONNECT 17   /**< In-game link loss (leave character)	*/
#define CON_OEDIT 18        /**< OLC mode - object editor		*/
#define CON_REDIT 19        /**< OLC mode - room editor		*/
#define CON_ZEDIT 20        /**< OLC mode - zone info editor		*/
#define CON_MEDIT 21        /**< OLC mode - mobile editor		*/
#define CON_SEDIT 22        /**< OLC mode - shop editor		*/
#define CON_TEDIT 23        /**< OLC mode - text editor		*/
#define CON_CEDIT 24        /**< OLC mode - conf editor		*/
#define CON_AEDIT 25        /**< OLC mode - social (action) edit      */
#define CON_TRIGEDIT 26     /**< OLC mode - trigger edit              */
#define CON_HEDIT 27        /**< OLC mode - help edit */
#define CON_QEDIT 28        /**< OLC mode - quest edit */
#define CON_PREFEDIT 29     /**< OLC mode - preference edit */
#define CON_IBTEDIT 30      /**< OLC mode - idea/bug/typo edit */
#define CON_MSGEDIT 31      /**< OLC mode - message editor */
#define CON_SPEDIT 32       /**< OLC mode - spell editor	*/
#define CON_GEDIT 33        /**< OLC mode - goal editor	*/
#define CON_GET_PROTOCOL 34 /**< Used at log-in while attempting to get protocols > */
#define CON_REROLL 35
#define CON_QHOME 36
#define CON_RB_SKILL 37
#define CON_RB_NEW_CLASS 38
#define CON_RB_REROLL 39
#define CON_RB_QATTRS 40
#define CON_ELEVATE_CONF 41
#define CON_IMM_CONF 42
#define CON_REMOTE 43
#define CON_RB_QHOMETOWN 44
#define CON_QACCEPT 45 /**< Quest accept confirmation */

/* OLC States range - used by IS_IN_OLC and IS_PLAYING */
#define FIRST_OLC_STATE CON_OEDIT /**< The first CON_ state that is an OLC */
#define LAST_OLC_STATE CON_GEDIT  /**< The last CON_ state that is an OLC  */

/* Character equipment positions: used as index for char_data.equipment[] */
/* NOTE: Don't confuse these constants with the ITEM_ bitvectors
 which control the valid places you can wear a piece of equipment.
 For example, there are two neck positions on the player, and items
 only get the generic neck type. */
#define WEAR_LIGHT 0 /**< Equipment Location Light */
#define WEAR_HEAD 1  /**< Equipment Location Head */
#define WEAR_EAR_R 2
#define WEAR_EAR_L 3
#define WEAR_FACE 4
#define WEAR_NOSE 5
#define WEAR_NECK_1 6    /**< Equipment Location Neck #1 */
#define WEAR_NECK_2 7    /**< Equipment Location Neck #2 */
#define WEAR_BODY 8      /**< Equipment Location Body */
#define WEAR_ARMS 9      /**< Equipment Location Arms */
#define WEAR_HANDS 10    /**< Equipment Location Hands */
#define WEAR_WRIST_R 11  /**< Equipment Location Right Wrist */
#define WEAR_WRIST_L 12  /**< Equipment Location Left Wrist */
#define WEAR_FINGER_R 13 /**< Equipment Location Right Finger */
#define WEAR_FINGER_L 14 /**< Equipment Location Left Finger */
#define WEAR_WAIST 15    /**< Equipment Location Waist */
#define WEAR_LEGS 16     /**< Equipment Location Legs */
#define WEAR_FEET 17     /**< Equipment Location Feet */
#define WEAR_ABOUT 18    /**< Equipment Location about body (like a cape)*/
#define WEAR_SHIELD 19   /**< Equipment Location Shield */
#define WEAR_WIELD 20    /**< Equipment Location Weapon */
#define WEAR_HOLD 21     /**< Equipment Location held in offhand */
#define WEAR_WINGS 22
#define WEAR_INSIGNE 23
#define WEAR_QUIVER 24
/** Total number of available equipment locations */
#define NUM_WEARS 25

/* object-related defines */
/* Item types: used by obj_data.obj_flags.type_flag */
#define ITEM_LIGHT 1      /**< Item is a light source	*/
#define ITEM_SCROLL 2     /**< Item is a scroll		*/
#define ITEM_WAND 3       /**< Item is a wand		*/
#define ITEM_STAFF 4      /**< Item is a staff		*/
#define ITEM_WEAPON 5     /**< Item is a weapon		*/
#define ITEM_FURNITURE 6  /**< Sittable Furniture		*/
#define ITEM_AMMO 7       /**< Item is an ammo for bows and fireweapons */
#define ITEM_TREASURE 8   /**< Item is a treasure, not gold	*/
#define ITEM_ARMOR 9      /**< Item is armor		*/
#define ITEM_POTION 10    /**< Item is a potion		*/
#define ITEM_WORN 11      /**< Unimplemented		*/
#define ITEM_OTHER 12     /**< Misc object			*/
#define ITEM_TRASH 13     /**< Trash - shopkeepers won't buy	*/
#define ITEM_TRAP 14      /**< Unimplemented		*/
#define ITEM_CONTAINER 15 /**< Item is a container		*/
#define ITEM_NOTE 16      /**< Item is note 		*/
#define ITEM_DRINKCON 17  /**< Item is a drink container	*/
#define ITEM_KEY 18       /**< Item is a key		*/
#define ITEM_FOOD 19      /**< Item is food			*/
#define ITEM_MONEY 20     /**< Item is money (gold)		*/
#define ITEM_PEN 21       /**< Item is a pen		*/
#define ITEM_BOAT 22      /**< Item is a boat		*/
#define ITEM_FOUNTAIN 23  /**< Item is a fountain		*/
#define ITEM_WINGS 24
#define ITEM_CORPSE 25
#define ITEM_PORTAL 26
#define ITEM_BOOK 27
#define ITEM_PLANT 28 /**< Item is a plant       */
#define ITEM_FIREWEAPON 29
#define ITEM_MAGIC_STONE 30 /**< Item is a magic stone for quest completion */
#define ITEM_CARDS 31       /**< Item is a card deck or cards */
/** Total number of item types.*/
#define NUM_ITEM_TYPES 32

/* Take/Wear flags: used by obj_data.obj_flags.wear_flags */
#define ITEM_WEAR_TAKE 0   /**< Item can be taken */
#define ITEM_WEAR_FINGER 1 /**< Item can be worn on finger */
#define ITEM_WEAR_NECK 2   /**< Item can be worn around neck */
#define ITEM_WEAR_BODY 3   /**< Item can be worn on body */
#define ITEM_WEAR_HEAD 4   /**< Item can be worn on head */
#define ITEM_WEAR_LEGS 5   /**< Item can be worn on legs */
#define ITEM_WEAR_FEET 6   /**< Item can be worn on feet */
#define ITEM_WEAR_HANDS 7  /**< Item can be worn on hands	*/
#define ITEM_WEAR_ARMS 8   /**< Item can be worn on arms */
#define ITEM_WEAR_SHIELD 9 /**< Item can be used as a shield */
#define ITEM_WEAR_ABOUT 10 /**< Item can be worn about body */
#define ITEM_WEAR_WAIST 11 /**< Item can be worn around waist */
#define ITEM_WEAR_WRIST 12 /**< Item can be worn on wrist */
#define ITEM_WEAR_WIELD 13 /**< Item can be wielded */
#define ITEM_WEAR_HOLD 14  /**< Item can be held */
#define ITEM_WEAR_WINGS 15
#define ITEM_WEAR_EAR 16
#define ITEM_WEAR_FACE 17
#define ITEM_WEAR_NOSE 18
#define ITEM_WEAR_INSIGNE 19
#define ITEM_WEAR_QUIVER 20
/** Total number of item wears */
#define NUM_ITEM_WEARS 21

/* Extra object flags: used by obj_data.obj_flags.extra_flags */
#define ITEM_GLOW 0             /**< Item is glowing */
#define ITEM_HUM 1              /**< Item is humming */
#define ITEM_NORENT 2           /**< Item cannot be rented */
#define ITEM_NODONATE 3         /**< Item cannot be donated */
#define ITEM_NOINVIS 4          /**< Item cannot be made invis	*/
#define ITEM_INVISIBLE 5        /**< Item is invisible */
#define ITEM_MAGIC 6            /**< Item is magical */
#define ITEM_NODROP 7           /**< Item is cursed: can't drop */
#define ITEM_BLESS 8            /**< Item is blessed */
#define ITEM_ANTI_GOOD 9        /**< Not usable by good people	*/
#define ITEM_ANTI_EVIL 10       /**< Not usable by evil people	*/
#define ITEM_ANTI_NEUTRAL 11    /**< Not usable by neutral people */
#define ITEM_ANTI_MAGIC_USER 12 /**< Not usable by mages */
#define ITEM_ANTI_CLERIC 13     /**< Not usable by clerics */
#define ITEM_ANTI_THIEF 14      /**< Not usable by thieves */
#define ITEM_ANTI_WARRIOR 15    /**< Not usable by warriors */
#define ITEM_NOSELL 16          /**< Shopkeepers won't touch it */
#define ITEM_TWO_HANDS 17
#define ITEM_POISONED 18
#define ITEM_ANTI_DRUID 19
#define ITEM_ANTI_BARD 20
#define ITEM_QUEST 21 /**< Item is a quest item         */
#define ITEM_ANTI_RANGER 22
#define ITEM_NOLOCATE 23 /**< Item cannot be found by locate object spell */
/** Total number of item flags */
#define NUM_ITEM_FLAGS 24

/* Modifier constants used with obj affects ('A' fields) */
#define APPLY_NONE 0           /**< No effect			*/
#define APPLY_STR 1            /**< Apply to strength		*/
#define APPLY_DEX 2            /**< Apply to dexterity		*/
#define APPLY_INT 3            /**< Apply to intelligence	*/
#define APPLY_WIS 4            /**< Apply to wisdom		*/
#define APPLY_CON 5            /**< Apply to constitution	*/
#define APPLY_CHA 6            /**< Apply to charisma		*/
#define APPLY_CLASS 7          /**< Reserved			*/
#define APPLY_LEVEL 8          /**< Reserved			*/
#define APPLY_AGE 9            /**< Apply to age			*/
#define APPLY_CHAR_WEIGHT 10   /**< Apply to weight		*/
#define APPLY_CHAR_HEIGHT 11   /**< Apply to height		*/
#define APPLY_MANA 12          /**< Apply to max mana		*/
#define APPLY_HIT 13           /**< Apply to max hit points	*/
#define APPLY_MOVE 14          /**< Apply to max move points	*/
#define APPLY_GOLD 15          /**< Reserved			*/
#define APPLY_EXP 16           /**< Reserved			*/
#define APPLY_AC 17            /**< Apply to Armor Class		*/
#define APPLY_HITROLL 18       /**< Apply to hitroll		*/
#define APPLY_DAMROLL 19       /**< Apply to damage roll		*/
#define APPLY_SAVING_PARA 20   /**< Apply to save throw: paralysis	*/
#define APPLY_SAVING_ROD 21    /**< Apply to save throw: rods	*/
#define APPLY_SAVING_PETRI 22  /**< Apply to save throw: petrif	*/
#define APPLY_SAVING_BREATH 23 /**< Apply to save throw: breath	*/
#define APPLY_SAVING_SPELL 24  /**< Apply to save throw: spells	*/
/** Total number of applies */
#define NUM_APPLIES 25

/* Equals the total number of SAVING_* defines in spells.h */
#define NUM_OF_SAVING_THROWS 5

/* Container flags - value[1] */
#define CONT_CLOSEABLE (1 << 0) /**< Container can be closed	*/
#define CONT_PICKPROOF (1 << 1) /**< Container is pickproof	*/
#define CONT_CLOSED (1 << 2)    /**< Container is closed		*/
#define CONT_LOCKED (1 << 3)    /**< Container is locked		*/

/* Some different kind of liquids for use in values of drink containers */
#define LIQ_WATER 0       /**< Liquid type water */
#define LIQ_BEER 1        /**< Liquid type beer */
#define LIQ_WINE 2        /**< Liquid type wine */
#define LIQ_ALE 3         /**< Liquid type ale */
#define LIQ_DARKALE 4     /**< Liquid type darkale */
#define LIQ_WHISKY 5      /**< Liquid type whisky */
#define LIQ_LEMONADE 6    /**< Liquid type lemonade */
#define LIQ_FIREBRT 7     /**< Liquid type firebrt */
#define LIQ_LOCALSPC 8    /**< Liquid type localspc */
#define LIQ_SLIME 9       /**< Liquid type slime */
#define LIQ_MILK 10       /**< Liquid type milk */
#define LIQ_TEA 11        /**< Liquid type tea */
#define LIQ_COFFE 12      /**< Liquid type coffee */
#define LIQ_BLOOD 13      /**< Liquid type blood */
#define LIQ_SALTWATER 14  /**< Liquid type saltwater */
#define LIQ_CLEARWATER 15 /**< Liquid type clearwater */
#define LIQ_NECTAR 16
#define LIQ_CHAMPAGNE 17
#define LIQ_HIDROMEL 18
#define LIQ_SIDRA 19
#define LIQ_RUM 20
/** Total number of liquid types */
#define NUM_LIQ_TYPES 21

/* other miscellaneous defines */
/* Player conditions */
#define DRUNK 0  /**< Player drunk condition */
#define HUNGER 1 /**< Player hunger condition */
#define THIRST 2 /**< Player thirst condition */

/* Sun state for weather_data */
#define SUN_DARK 0  /**< Night time */
#define SUN_RISE 1  /**< Dawn */
#define SUN_LIGHT 2 /**< Day time */
#define SUN_SET 3   /**< Dusk */

/* Sky conditions for weather_data */
#define SKY_CLOUDLESS 0 /**< Weather = No clouds */
#define SKY_CLOUDY 1    /**< Weather = Cloudy */
#define SKY_RAINING 2   /**< Weather = Rain */
#define SKY_LIGHTNING 3 /**< Weather = Lightning storm */
#define SKY_SNOWING 4   /**< Weather = Snowing */

#define CLIM_TEMPEADO 0
#define CLIM_CHUVOSO 1
#define CLIM_TROPICAL 2
#define CLIM_FRIO_SECO 3
#define CLIM_DESERTO 4
#define NUM_CLIM_FLAGS 5

/* Types of command  */
#define CMD_NOARG 0
#define CMD_ONEARG 1
#define CMD_TWOARG 2
#define CMD_THREEARG 3

#define CMD_ARG_MOB 0
#define CMD_ARG_PLAYER 1
#define CMD_ARG_OBJ 2
#define CMD_ARG_MONEY 3
#define CMD_ARG_SKILL 4
#define CMD_ARG_ALL 5
#define CMD_ARG_OUT 6
#define CMD_ARG_DIR 7
#define CMD_ARG_ZON 8
#define CMD_ARG_SKY 9

#define MAX_COMMAND 780

/* Rent codes */
#define RENT_UNDEF 0    /**< Character inv save status = undefined */
#define RENT_CRASH 1    /**< Character inv save status = game crash */
#define RENT_RENTED 2   /**< Character inv save status = rented */
#define RENT_CRYO 3     /**< Character inv save status = cryogenics */
#define RENT_FORCED 4   /**< Character inv save status = forced rent */
#define RENT_TIMEDOUT 5 /**< Character inv save status = timed out */

/* Settings for Bit Vectors */
#define RF_ARRAY_MAX 4 /**< # Bytes in Bit vector - Room flags */
#define PM_ARRAY_MAX 4 /**< # Bytes in Bit vector - Act and Player flags */
#define PR_ARRAY_MAX 4 /**< # Bytes in Bit vector - Player Pref Flags */
#define AF_ARRAY_MAX 4 /**< # Bytes in Bit vector - Affect flags */
#define RM_ARRAY_MAX 4 /**< # Bytes in Bit vector - Remort Flags */
#define TW_ARRAY_MAX 4 /**< # Bytes in Bit vector - Obj Wear Locations */
#define EF_ARRAY_MAX 4 /**< # Bytes in Bit vector - Obj Extra Flags */
#define ZN_ARRAY_MAX 4 /**< # Bytes in Bit vector - Zone Flags */

/* other #defined constants */
/* **DO**NOT** blindly change the number of levels in your MUD merely by
 * changing these numbers and without changing the rest of the code to match.
 * Other changes throughout the code are required.  See coding.doc for details.
 *
 * LVL_IMPL should always be the HIGHEST possible immortal level, and
 * LVL_IMMORT should always be the LOWEST immortal level.  The number of
 * mortal levels will always be LVL_IMMORT - 1. */

#define LVL_IMPL 110
#define LVL_CREATOR 109
#define LVL_GRGOD 108
#define LVL_GOD 107
#define LVL_DEMIGOD 106
#define LVL_GRIMM 105
#define LVL_ANCIENT 104
#define LVL_IMM3 103
#define LVL_IMM2 102
#define LVL_IMMORT 101

#define LVL_DEMI_NEWBIE 0
#define LVL_DEMI_QUEST 1
#define LVL_DEMI_REINC 2

/** Minimum level to build and to run the saveall command */
#define LVL_BUILDER LVL_IMMORT

#define ROOM_VOID 0
#define ROOM_LIMBO 1
#define ROOM_STORE 2
#define ROOM_START 50
#define ROOM_DONATION 51
#define ROOM_RESSURECT 52

/** Arbitrary number that won't be in a string */
#define MAGIC_NUMBER (0x06)

/** OPT_USEC determines how many commands will be processed by the MUD per
 * second and how frequently it does socket I/O.  A low setting will cause
 * actions to be executed more frequently but will increase overhead due to
 * more cycling to check.  A high setting (e.g. 1 Hz) may upset your players
 * as actions (such as large speedwalking chains) take longer to be executed.
 * You shouldn't need to adjust this.
 * This will equate to 10 passes per second.
 * @see PASSES_PER_SEC
 * @see RL_SEC
 */
#define OPT_USEC 100000
/** How many heartbeats equate to one real second.
 * @see OPT_USEC
 * @see RL_SEC
 */
#define PASSES_PER_SEC (1000000 / OPT_USEC)
/** Used with other macros to define at how many heartbeats a control loop
 * gets executed. Helps to translate pulse counts to real seconds for
 * human comprehension.
 * @see PASSES_PER_SEC
 */
#define RL_SEC *PASSES_PER_SEC

/** Controls when a zone update will occur. */
#define PULSE_ZONE (10 RL_SEC)
/** Controls when mobile (NPC) actions and updates will occur. */
#define PULSE_MOBILE (10 RL_SEC)
/** Controls when mobile emotion and emote updates will occur. */
#define PULSE_MOB_EMOTION (4 RL_SEC)
/** Controls the time between turns of combat. */
#define PULSE_VIOLENCE (2 RL_SEC)
/** Controls when characters and houses (if implemented) will be autosaved.
 * @see CONFIG_AUTO_SAVE
 */
#define PULSE_AUTOSAVE (60 RL_SEC)
/** Controls when checks are made for idle name and password CON_ states */
#define PULSE_IDLEPWD (15 RL_SEC)
/** Currently unused. */
#define PULSE_SANITY (30 RL_SEC)
/** How often to log # connected sockets and # active players.
 * Currently set for 5 minutes.
 */
#define PULSE_USAGE (5 * 60 RL_SEC)
/** Controls when to save the current ingame MUD time to disk.
 * This should be set >= SECS_PER_MUD_HOUR */
#define PULSE_TIMESAVE (30 * 60 RL_SEC)
/* Variables for the output buffering system */
#define MAX_SOCK_BUF (24 * 1024) /**< Size of kernel's sock buf   */
#define MAX_PROMPT_LENGTH 96     /**< Max length of prompt        */
#define GARBAGE_SPACE 32         /**< Space for **OVERFLOW** etc  */
#define SMALL_BUFSIZE 1024       /**< Static output buffer size   */
/** Max amount of output that can be buffered */
#define LARGE_BUFSIZE (MAX_SOCK_BUF - GARBAGE_SPACE - MAX_PROMPT_LENGTH)

#define MAX_STRING_LENGTH 49152          /**< Max length of string, as defined */
#define MAX_INPUT_LENGTH 512             /**< Max length per *line* of input */
#define MAX_RAW_INPUT_LENGTH (12 * 1024) /**< Max size of *raw* input */
#define MAX_ALIAS_LENGTH 8192            /**< Max length for alias replacement */
#define MAX_MESSAGES 506                 /**< Max Different attack message types */
#define MAX_NAME_LENGTH 20               /**< Max PC/NPC name length */
#define MAX_PWD_LENGTH 30                /**< Max PC password length */
#define MAX_TITLE_LENGTH 80              /**< Max PC title length */
#define HOST_LENGTH 40                   /**< Max hostname resolution length */
#define PLR_DESC_LENGTH 1024             /**< Max length for PC description - 4096 default*/
#define MAX_SKILLS 399                   /**< Max number of skills/spells */
#define MAX_AFFECT 32                    /**< Max number of player affections */
#define MAX_OBJ_AFFECT 6                 /**< Max object affects */
#define MAX_NOTE_LENGTH 4000             /**< Max length of text on a note obj */
#define MAX_LAST_ENTRIES 6000            /**< Max log entries?? */
#define MAX_HELP_KEYWORDS 256            /**< Max length of help keyword string */
#define MAX_HELP_ENTRY MAX_STRING_LENGTH /**< Max size of help entry */
#define MAX_COMPLETED_QUESTS 1024        /**< Maximum number of completed quests allowed */

#define MAX_GOLD 2140000000   /**< Maximum possible on hand gold (2.14 Billion) */
#define MAX_BANK 2140000000   /**< Maximum possible in bank gold (2.14 Billion) */
#define MAX_QP (MAX_BANK / 2) /**< Maximum possible quest points (half of MAX_BANK) */

/* Character stat limits to prevent overflow of sbyte type (-128 to 127) */
#define MAX_HITROLL 100  /**< Maximum hitroll value for characters */
#define MIN_HITROLL -100 /**< Minimum hitroll value for characters */
#define MAX_DAMROLL 100  /**< Maximum damroll value for characters */
#define MIN_DAMROLL -100 /**< Minimum damroll value for characters */

/* Armor Class limits (lower AC is better) */
#define MIN_NPC_AC -1000 /**< Minimum (best) armor class value for mobs */
#define MIN_PC_AC -200   /**< Minimum (best) armor class value for players */
#define MAX_AC 100       /**< Maximum (worst) armor class value for all characters */

/** Define the largest set of commands for a trigger.
 * 16k should be plenty and then some. */
#define MAX_CMD_LENGTH 16384

/* Type Definitions */
typedef signed char sbyte;          /**< 1 byte; vals = -127 to 127 */
typedef unsigned char ubyte;        /**< 1 byte; vals = 0 to 255 */
typedef signed short int sh_int;    /**< 2 bytes; vals = -32,768 to 32,767 */
typedef unsigned short int ush_int; /**< 2 bytes; vals = 0 to 65,535 */
#if !defined(__cplusplus)           /* Anyone know a portable method? */
typedef char bool;                  /**< Technically 1 signed byte; vals should only = TRUE or FALSE. */
#endif

#if !defined(CIRCLE_WINDOWS) || defined(LCC_WIN32) /* Hm, sysdep.h? */
typedef signed char byte;                          /**< Technically 1 signed byte; vals should only = TRUE or FALSE. */
#endif

/* Various virtual (human-reference) number types. */
typedef IDXTYPE room_vnum; /**< vnum specifically for room */
typedef IDXTYPE obj_vnum;  /**< vnum specifically for object */
typedef IDXTYPE mob_vnum;  /**< vnum specifically for mob (NPC) */
typedef IDXTYPE zone_vnum; /**< vnum specifically for zone */
typedef IDXTYPE shop_vnum; /**< vnum specifically for shop */
typedef IDXTYPE trig_vnum; /**< vnum specifically for triggers */
typedef IDXTYPE qst_vnum;  /**< vnum specifically for quests */

/* Various real (array-reference) number types. */
typedef IDXTYPE room_rnum; /**< references an instance of a room */
typedef IDXTYPE obj_rnum;  /**< references an instance of a obj */
typedef IDXTYPE mob_rnum;  /**< references an instance of a mob (NPC) */
typedef IDXTYPE zone_rnum; /**< references an instance of a zone */
typedef IDXTYPE shop_rnum; /**< references an instance of a shop */
typedef IDXTYPE trig_rnum; /**< references an instance of a trigger */
typedef IDXTYPE qst_rnum;  /**< references an instance of a quest */

/** Bitvector type for 32 bit unsigned long bitvectors. 'unsigned long long'
 * will give you at least 64 bits if you have GCC. You'll have to search
 * throughout the code for "bitvector_t" and change them yourself if you'd
 * like this extra flexibility. */
typedef unsigned long int bitvector_t;

/** Extra description: used in objects, mobiles, and rooms. For example,
 * a 'look hair' might pull up an extra description (if available) for
 * the mob, object or room.
 * Multiple extra descriptions on the same object are implemented as a
 * linked list. */
struct extra_descr_data {
    char *keyword;                 /**< Keyword for look/examine  */
    char *description;             /**< What is shown when this keyword is 'seen' */
    struct extra_descr_data *next; /**< Next description for this mob/obj/room */
};

/* object-related structures */
/**< Number of elements in the object value array. Raising this will provide
 * more configurability per object type, and shouldn't break anything.
 * DO NOT LOWER from the default value of 4. */
#define NUM_OBJ_VAL_POSITIONS 4

/** object flags used in obj_data. These represent the instance values for
 * a real object, values that can change during gameplay. */
struct obj_flag_data {
    int value[NUM_OBJ_VAL_POSITIONS]; /**< Values of the item (see list)    */
    byte type_flag;                   /**< Type of item			    */
    int level;                        /**< Minimum level to use object	    */
    int wear_flags[TW_ARRAY_MAX];     /**< Where you can wear it, if wearable */
    int extra_flags[EF_ARRAY_MAX];    /**< If it hums, glows, etc.	    */
    int weight;                       /**< Weight of the object */
    int cost;                         /**< Value when sold             */
    int cost_per_day;                 /**< Rent cost per real day */
    int timer;                        /**< Timer for object             */
    int bitvector[AF_ARRAY_MAX];      /**< Affects characters           */
};

/** Used in obj_file_elem. DO NOT CHANGE if you are using binary object files
 * and already have a player base and don't want to do a player wipe. */
struct obj_affected_type {
    byte location;  /**< Which ability to change (APPLY_XXX) */
    sbyte modifier; /**< How much it changes by              */
};

/** The Object structure. */
struct obj_data {
    obj_rnum item_number; /**< The unique id of this object instance. */
    room_rnum in_room;    /**< What room is the object lying in, or -1? */

    struct obj_flag_data obj_flags;                    /**< Object information            */
    struct obj_affected_type affected[MAX_OBJ_AFFECT]; /**< affects */

    char *name;                              /**< Keyword reference(s) for object. */
    char *description;                       /**< Shown when the object is lying in a room. */
    char *short_description;                 /**< Shown when worn, carried, in a container */
    char *action_description;                /**< Displays when (if) the object is used */
    struct extra_descr_data *ex_description; /**< List of extra descriptions */
    struct char_data *carried_by;            /**< Points to PC/NPC carrying, or NULL */
    struct char_data *worn_by;               /**< Points to PC/NPC wearing, or NULL */
    sh_int worn_on;                          /**< If the object can be worn, where can it be worn? */

    struct obj_data *in_obj;   /**< Points to carrying object, or NULL */
    struct obj_data *contains; /**< List of objects being carried, or NULL */

    long script_id;                       /**< used by DG triggers - fetch only with obj_script_id()  */
    struct trig_proto_list *proto_script; /**< list of default triggers  */
    struct script_data *script;           /**< script info for the object */

    struct obj_data *next_content;  /**< For 'contains' lists   */
    struct obj_data *next;          /**< For the object list */
    struct char_data *sitting_here; /**< For furniture, who is sitting in it */

    struct list_data *events; /**< Used for object events */
};

/** Instance info for an object that gets saved to disk.
 * DO NOT CHANGE if you are using binary object files
 * and already have a player base and don't want to do a player wipe. */
struct obj_file_elem {
    obj_vnum item_number; /**< The prototype, non-unique info for this object. */

#if USE_AUTOEQ
    sh_int location; /**< If re-equipping objects on load, wear object here */
#endif
    int value[NUM_OBJ_VAL_POSITIONS];                  /**< Current object values */
    int extra_flags[EF_ARRAY_MAX];                     /**< Object extra flags */
    int weight;                                        /**< Object weight */
    int timer;                                         /**< Current object timer setting */
    int bitvector[AF_ARRAY_MAX];                       /**< Object affects */
    struct obj_affected_type affected[MAX_OBJ_AFFECT]; /**< Affects to mobs */
};

/** Header block for rent files.
 * DO NOT CHANGE the structure if you are using binary object files
 * and already have a player base and don't want to do a player wipe.
 * If you are using binary player files, feel free to turn the spare
 * variables into something more meaningful, as long as you keep the
 * int datatype.
 * NOTE: This is *not* used with the ascii playerfiles.
 * NOTE 2: This structure appears to be unused in this codebase? */
struct rent_info {
    int time;
    int rentcode;          /**< How this character rented */
    int net_cost_per_diem; /**< ? Appears to be unused ? */
    int gold;              /**< ? Appears to be unused ? */
    int account;           /**< ? Appears to be unused ? */
    int nitems;            /**< ? Appears to be unused ? */
    int spare0;
    int spare1;
    int spare2;
    int spare3;
    int spare4;
    int spare5;
    int spare6;
    int spare7;
};

/* room-related structures */

/** Direction (north, south, east...) information for rooms. */
struct room_direction_data {
    char *general_description; /**< Show to char looking in this direction. */
    char *keyword;             /**< for interacting (open/close) this direction */

    int /*bitvector_t*/ exit_info; /**< Door, and what type? */
    obj_vnum key;                  /**< Key's vnum (-1 for no key) */
    room_rnum to_room;             /**< Where direction leads, or NOWHERE if not defined */
};

/** The Room Structure. */
struct room_data {
    room_vnum number;                                    /**< Rooms number (vnum) */
    zone_rnum zone;                                      /**< Room zone (for resetting) */
    int sector_type;                                     /**< sector type (move/hide) */
    int room_flags[RF_ARRAY_MAX];                        /**< INDOORS, DARK, etc */
    char *name;                                          /**< Room name */
    char *description;                                   /**< Shown when entered, looked at */
    struct extra_descr_data *ex_description;             /**< Additional things to look at */
    struct room_direction_data *dir_option[NUM_OF_DIRS]; /**< Directions */
    byte light;                                          /**< Number of lightsources in room */
    SPECIAL(*func);                                      /**< Points to special function attached to room */
    struct trig_proto_list *proto_script;                /**< list of default triggers */
    struct script_data *script;                          /**< script info for the room */
    struct obj_data *contents;                           /**< List of items in room */
    struct char_data *people;                            /**< List of NPCs / PCs in room */
    struct char_data *listeners;                         /**< List of chars listening to this room */

    struct list_data *events;
};

/* Define os possíveis objetivos de longo prazo da IA */
#define GOAL_NONE 0
#define GOAL_GOTO_SHOP_TO_SELL 1
#define GOAL_RETURN_TO_POST 2
#define GOAL_HUNT_TARGET 3
#define GOAL_GOTO_SHOP_TO_BUY 4
#define GOAL_POST_QUEST 5
#define GOAL_GET_GOLD 6
#define GOAL_GOTO_QUESTMASTER 7
#define GOAL_ACCEPT_QUEST 8
#define GOAL_COMPLETE_QUEST 9
#define GOAL_MINE 10
#define GOAL_FISH 11
#define GOAL_FORAGE 12
#define GOAL_EAVESDROP 13
#define GOAL_COLLECT_KEY 14
#define GOAL_FOLLOW 15

/*
 * Estrutura para armazenar os "genes" de um mob, que podem evoluir.
 */
struct mob_genetics {
    int wimpy_tendency; /* Tendência de fuga. Varia de 0 a 100. */
    /* Futuramente, podemos adicionar outros genes aqui: */
    int loot_tendency;
    int equip_tendency;
    int roam_tendency;
    int brave_prevalence;
    int group_tendency;
    int use_tendency;
    int trade_tendency;
    int quest_tendency;         /* Tendência de aceitar quests. Varia de 0 a 100. */
    int adventurer_tendency;    /* Tendência de ser aventureiro/explorar. Varia de 0 a 100. */
    int follow_tendency;        /* Tendência de seguir outros chars sem grupo. Varia de 0 a 100. */
    int healing_tendency;       /* Tendência de curar aliados. Varia de 0 a 100. */
    int emotional_intelligence; /* Inteligência emocional. 0-100. Afeta volatilidade e estabilização emocional. */
};

/**
 * Big Five (OCEAN) Personality Model Structure
 * Phase 1: Neuroticism (N) - ACTIVE
 * Phase 2: Conscientiousness (C) - ACTIVE
 * Phase 3: Agreeableness (A) and Extraversion (E) - ACTIVE
 * Phase 4: Openness (O) - Future use
 *
 * All trait base values normalized to range [0.0 - 1.0]
 * - 0.0 = minimum trait expression
 * - 0.5 = average/neutral
 * - 1.0 = maximum trait expression
 *
 * For A and E the three-component model applies:
 *   Trait_final = clamp(Trait_base + Trait_builder_modifier/100 + Trait_emotional_modulation, 0, 1)
 *   - Trait_base: Gaussian-generated at spawn (persistent)
 *   - Trait_builder_modifier: MEDIT-set integer delta -50..+50 (stored in prototype)
 *   - Trait_emotional_modulation: runtime-only SEC modulation, |mod| <= 0.10
 *
 * NEUROTICISM (N) - Emotional Stability vs. Sensitivity
 * - Low N (0.0): Emotionally stable, calm, not easily upset
 * - High N (1.0): Emotionally reactive, anxious, threat-sensitive
 * - Functions as emotional gain amplifier for aversive emotions only
 *
 * AGREEABLENESS (A) - Compassion vs. Antagonism
 * - Low A (0.0): Hostile, retaliatory, uncooperative
 * - High A (1.0): Cooperative, forgiving, socially warm
 *
 * EXTRAVERSION (E) - Social Engagement vs. Introversion
 * - Low E (0.0): Solitary, avoids interaction, low social initiative
 * - High E (1.0): Sociable, initiates contact, high social payoff weighting
 */
struct mob_personality {
    float openness;                     /* (O) Cognitive flexibility - Trait_base, ACTIVE Phase 4 */
    float conscientiousness;            /* (C) Self-discipline/control - ACTIVE Phase 2 */
    float extraversion;                 /* (E) Social engagement - Trait_base, ACTIVE Phase 3 */
    float agreeableness;                /* (A) Compassion/cooperation - Trait_base, ACTIVE Phase 3 */
    float neuroticism;                  /* (N) Emotional sensitivity - ACTIVE Phase 1 */
    byte openness_initialized;          /* Flag: 1 if O set (file/random), 0 if uninitialized */
    byte conscientiousness_initialized; /* Flag: 1 if C set (file/random), 0 if uninitialized */
    byte agreeableness_initialized;     /* Flag: 1 if A base set (file/random), 0 if uninitialized */
    byte extraversion_initialized;      /* Flag: 1 if E base set (file/random), 0 if uninitialized */
    int openness_modifier;              /* Builder modifier Trait_builder_modifier: -50..+50 (0 = neutral) */
    int agreeableness_modifier;         /* Builder modifier Trait_builder_modifier: -50..+50 (0 = neutral) */
    int extraversion_modifier;          /* Builder modifier Trait_builder_modifier: -50..+50 (0 = neutral) */
    int conscientiousness_modifier;     /* Builder modifier Trait_builder_modifier: -50..+50 (0 = neutral) */
    int neuroticism_modifier;           /* Builder modifier Trait_builder_modifier: -50..+50 (0 = neutral) */
};

/**
 * Estrutura para um item desejado na wishlist de um mob
 */
struct mob_wishlist_item {
    obj_vnum vnum;                  /* Virtual number do item desejado */
    int priority;                   /* Prioridade do item (score do evaluate_item_for_mob) */
    time_t added_time;              /* Quando foi adicionado à wishlist */
    struct mob_wishlist_item *next; /* Próximo item na lista */
};

/**
 * Emotion memory system - tracks recent interactions with entities for persistent emotional responses
 *
 * DESIGN PHILOSOPHY:
 * - Memories are RUNTIME-ONLY (not persisted to disk)
 * - Mob memories reset on zone reset/reboot - this is intentional
 * - Allows strategic gameplay: players can wait for zone reset to "reset" mob relationships
 * - Prevents stale memory corruption from extracted/dead entities
 * - Simple implementation with no disk I/O overhead
 *
 * ENTITY IDENTIFICATION:
 * - Players: GET_IDNUM (persistent unique ID, but memories themselves aren't saved)
 * - Mobs: char_script_id (runtime-only unique instance ID per boot session)
 *
 * MEMORY SIZE: 10 slots per mob using circular buffer
 * - Oldest memory automatically overwritten when buffer is full
 * - ~240 bytes per mob (negligible memory footprint)
 * - ~240KB for 1000 active mobs
 *
 * MEMORY WEIGHTING:
 * - Recent interactions have more weight (decay over time)
 * - Major events (rescue, theft, ally death, extreme violence) have 2x weight
 * - Memories older than 1 hour have minimal influence
 */
#define EMOTION_MEMORY_SIZE 20
#define ENTITY_TYPE_PLAYER 0
#define ENTITY_TYPE_MOB 1
#define ENTITY_TYPE_GLOBAL 2 /**< Sentinel for context-global MPLP traits (not agent-anchored) */
#define ENTITY_TYPE_MOB_SPECIES                                                                                        \
    3 /**< Mob prototype (agent id = vnum): what a mob learned about a kind of creature once the individual is gone */

/* Emotional profiles for mob personality initialization */
#define EMOTION_PROFILE_NEUTRAL 0    /**< Neutral profile - balanced emotions (default) */
#define EMOTION_PROFILE_AGGRESSIVE 1 /**< Aggressive profile - high anger, low trust/friendship */
#define EMOTION_PROFILE_DEFENSIVE 2  /**< Defensive profile - high fear/caution, low trust */
#define EMOTION_PROFILE_BALANCED 3   /**< Balanced profile - moderate all emotions */
#define EMOTION_PROFILE_SENSITIVE 4  /**< Sensitive profile - high empathy, low aggression */
#define EMOTION_PROFILE_CONFIDENT 5  /**< Confident profile - high courage, low fear */
#define EMOTION_PROFILE_GREEDY 6     /**< Greedy profile - high greed/envy, low compassion */
#define EMOTION_PROFILE_LOYAL 7      /**< Loyal profile - high loyalty/trust, high friendship */
#define EMOTION_PROFILE_NUM 8        /**< Total number of emotional profile types */

/* 4D Relational Decision Space dimensions */
#define DECISION_SPACE_DIMS 4       /**< Number of axes: Valence, Arousal, Dominance, Affiliation */
#define DECISION_AXIS_VALENCE 0     /**< Positive vs. negative evaluation of current interaction */
#define DECISION_AXIS_AROUSAL 1     /**< Activation / urgency level */
#define DECISION_AXIS_DOMINANCE 2   /**< Perceived control / assertiveness bias */
#define DECISION_AXIS_AFFILIATION 3 /**< Relational orientation toward target */

/* Personal drift bound (±% from profile baseline per axis/emotion weight) */
#define PERSONAL_DRIFT_MAX_PCT 20 /**< Maximum personal drift: ±20% of profile baseline weight */

/**
 * 4D Relational Decision State
 *
 * Represents the projected emotional state of a mob in the 4D relational space.
 * Computed per interaction via the Emotional Profile projection matrix.
 *
 * Axes:
 *  - Valence     : positive (+100) vs. negative (-100) evaluation of interaction
 *  - Arousal     : calm (0) to highly activated (100)
 *  - Dominance   : perceived control / assertiveness bias (-100 to +100)
 *  - Affiliation : relational orientation toward target (-100=avoidance, +100=approach)
 *
 * Note: Dominance is the subjective projected state (perceived control).
 *       Coping Potential is the separate objective situational capacity modifier.
 */
struct emotion_4d_state {
    float valence;     /**< Effective valence after contextual modulation (-100 to +100) */
    float arousal;     /**< Effective arousal after contextual modulation (0 to 100) */
    float dominance;   /**< Effective dominance: perceived control / assertiveness bias (-100 to +100) */
    float affiliation; /**< Effective affiliation toward target (-100 to +100) */

    float coping_potential; /**< Objective situational capacity modulator (0 to 100); separate from Dominance */

    /* Raw values before contextual modulation – used for debugging and auditing.
     * These represent (M_profile + ΔM_personal) * E: the drift-adjusted projection
     * BEFORE the Contextual Modulation Layer is applied. */
    float raw_valence;
    float raw_arousal;
    float raw_dominance;
    float raw_affiliation;

    bool valid; /**< TRUE if state has been computed for the current tick */
};

/* Emotion type constants for hybrid emotion system */
#define EMOTION_TYPE_FEAR 0
#define EMOTION_TYPE_ANGER 1
#define EMOTION_TYPE_HAPPINESS 2
#define EMOTION_TYPE_SADNESS 3
#define EMOTION_TYPE_FRIENDSHIP 4
#define EMOTION_TYPE_LOVE 5
#define EMOTION_TYPE_TRUST 6
#define EMOTION_TYPE_LOYALTY 7
#define EMOTION_TYPE_CURIOSITY 8
#define EMOTION_TYPE_GREED 9
#define EMOTION_TYPE_PRIDE 10
#define EMOTION_TYPE_COMPASSION 11
#define EMOTION_TYPE_ENVY 12
#define EMOTION_TYPE_COURAGE 13
#define EMOTION_TYPE_EXCITEMENT 14
#define EMOTION_TYPE_DISGUST 15
#define EMOTION_TYPE_SHAME 16
#define EMOTION_TYPE_PAIN 17
#define EMOTION_TYPE_HORROR 18
#define EMOTION_TYPE_HUMILIATION 19

/* Interaction types for emotion memory */
#define INTERACT_ATTACKED 0
#define INTERACT_HEALED 1
#define INTERACT_RECEIVED_ITEM 2
#define INTERACT_STOLEN_FROM 3
#define INTERACT_RESCUED 4
#define INTERACT_ASSISTED 5
#define INTERACT_SOCIAL_POSITIVE 6
#define INTERACT_SOCIAL_NEGATIVE 7
#define INTERACT_SOCIAL_VIOLENT 8
#define INTERACT_ALLY_DIED 9
#define INTERACT_WITNESSED_DEATH 10
#define INTERACT_QUEST_COMPLETE 11
#define INTERACT_QUEST_FAIL 12
#define INTERACT_BETRAYAL 13
#define INTERACT_WITNESSED_OFFENSIVE_MAGIC 14 /**< Witnessed harmful/debuff spell cast by this entity */
#define INTERACT_WITNESSED_SUPPORT_MAGIC 15   /**< Witnessed healing/buff spell cast by this entity */
#define INTERACT_ABANDON_ALLY 16   /**< Actor fled combat while group-members remained; witness = saw ally flee */
#define INTERACT_SACRIFICE_SELF 17 /**< Actor sacrificed itself for group (future: no execution path yet) */
#define INTERACT_DECEIVE 18        /**< Actor deceived another entity (future: no code trigger yet) */
#define INTERACT_SOCIAL_NEUTRAL 19 /**< Social episode with mixed/neutral consolidated valence (Peak-End result) */

struct emotion_memory {
    int entity_type;      /* ENTITY_TYPE_PLAYER or ENTITY_TYPE_MOB */
    long entity_id;       /* GET_IDNUM for players, char_script_id for mobs (runtime-only) */
    mob_vnum entity_vnum; /* Mob prototype vnum (NOBODY for players): lets MALP generalise to the species */
    bool malp_consumed;   /* Agent gone and this episode already consolidated into MALP (transfer once) */
    int interaction_type; /* Type of interaction (INTERACT_*) */
    int major_event;      /* 1 for major events (rescue, ally death, theft, extreme violence), 0 for normal */
    time_t timestamp;     /* When the interaction occurred (0 = unused slot) */
    char social_name[20]; /* Name of the social command if interaction was social (empty string otherwise) */
    float intensity;      /* Exponentially-decaying importance weight [0.0, 1.0]; 1.0 = fresh */

    /* Complete emotion snapshot - track all 20 emotions to see how each interaction affected them */
    /* Basic emotions */
    sh_int fear_level;      /* Fear at time of interaction (0-100) */
    sh_int anger_level;     /* Anger at time of interaction (0-100) */
    sh_int happiness_level; /* Happiness at time of interaction (0-100) */
    sh_int sadness_level;   /* Sadness at time of interaction (0-100) */

    /* Social emotions */
    sh_int friendship_level; /* Friendship at time of interaction (0-100) */
    sh_int love_level;       /* Love at time of interaction (0-100) */
    sh_int trust_level;      /* Trust at time of interaction (0-100) */
    sh_int loyalty_level;    /* Loyalty at time of interaction (0-100) */

    /* Motivational emotions */
    sh_int curiosity_level; /* Curiosity at time of interaction (0-100) */
    sh_int greed_level;     /* Greed at time of interaction (0-100) */
    sh_int pride_level;     /* Pride at time of interaction (0-100) */

    /* Empathic emotions */
    sh_int compassion_level; /* Compassion at time of interaction (0-100) */
    sh_int envy_level;       /* Envy at time of interaction (0-100) */

    /* Arousal emotions */
    sh_int courage_level;    /* Courage at time of interaction (0-100) */
    sh_int excitement_level; /* Excitement at time of interaction (0-100) */

    /* Negative/aversive emotions */
    sh_int disgust_level;     /* Disgust at time of interaction (0-100) */
    sh_int shame_level;       /* Shame at time of interaction (0-100) */
    sh_int pain_level;        /* Pain at time of interaction (0-100) */
    sh_int horror_level;      /* Horror at time of interaction (0-100) */
    sh_int humiliation_level; /* Humiliation at time of interaction (0-100) */

    /* Moral judgment tracking - for memory-based moral learning */
    sh_int moral_action_type;      /* Type of moral action (MORAL_ACTION_*) or -1 if none */
    sh_int moral_was_guilty;       /* 1 if judged guilty, 0 if innocent, -1 if not evaluated */
    sh_int moral_blameworthiness;  /* Blameworthiness score (0-100) or -1 if not evaluated */
    sh_int moral_outcome_severity; /* Actual outcome severity (0-100) or -1 if unknown */
    sh_int moral_regret_level;     /* How much regret after action (0-100) computed from emotion changes */
};

/**
 * SEC – Sistema de Emoções Concorrentes
 * Internal emotional state derived from the 4D Arousal partition.
 * All values ∈ [0.0, 1.0].  Only sec.c may write these fields.
 */
struct sec_state {
    float fear;         /**< Projected fear intensity from Arousal partition */
    float anger;        /**< Projected anger intensity from Arousal partition */
    float happiness;    /**< Projected happiness intensity from Arousal partition */
    float sadness;      /**< Projected sadness intensity: low valence + low dominance (passive loss) */
    float helplessness; /**< Smoothed helplessness: (1 − Dominance_normalised) */
    float disgust;      /**< Persistent disgust trait (mirrors emotion_disgust) */
};

/**
 * SEC personality baseline: passive-decay convergence target.
 * Initialised from the mob's emotional profile.
 */
struct sec_baseline {
    float fear_base;      /**< Resting fear level ∈ [0.0, 1.0] */
    float anger_base;     /**< Resting anger level ∈ [0.0, 1.0] */
    float happiness_base; /**< Resting happiness level ∈ [0.0, 1.0] */
    float sadness_base;   /**< Resting sadness level ∈ [0.0, 1.0] */
};

/* ── MALP/MPLP persistence levels (RFC-1002) ─────────────────────────────── */
#define MALP_PERSIST_LOW 0    /**< Low persistence: standard decay rate */
#define MALP_PERSIST_MEDIUM 1 /**< Medium persistence: moderate decay rate */
#define MALP_PERSIST_HIGH 2   /**< High persistence: slow decay (traumatic / major events) */

/* MPLP trait types (implicit behavioural modifiers) */
#define MPLP_TRAIT_AVOIDANCE 0               /**< Approach-avoidance: avoid this cue/agent */
#define MPLP_TRAIT_APPROACH 1                /**< Approach-avoidance: approach this cue/agent */
#define MPLP_TRAIT_AROUSAL_BIAS 2            /**< Increase arousal when cue/agent is present */
#define MPLP_TRAIT_EXHIBITION_RESPONSE 3     /**< Context-global: tendency to enjoy display/confidence behaviour */
#define MPLP_TRAIT_MODESTY_RESPONSE 4        /**< Context-global: tendency to prefer reserved/modest behaviour */
#define MPLP_TRAIT_MASCULINITY_RESPONSE 5    /**< Context-global: reaction to masculine-coded socials */
#define MPLP_TRAIT_FEMININITY_RESPONSE 6     /**< Context-global: reaction to feminine-coded socials */
#define MPLP_TRAIT_ANDROGYNY_TOLERANCE 7     /**< Context-global: tolerance for mixed/androgynous gender expression */
#define MPLP_TRAIT_GENDER_NORM_SENSITIVITY 8 /**< Context-global: sensitivity to gender-norm violations */

/* Category 1: Hierarchy / Social Power */
#define MPLP_TRAIT_DOMINANCE 9   /**< Context-global: tendency to assert dominance or challenge higher-status agents */
#define MPLP_TRAIT_SUBMISSION 10 /**< Context-global: tendency to yield, obey, or defer in status conflicts */
#define MPLP_TRAIT_AUTHORITY_RESPONSE 11 /**< Context-global: reaction to authority figures and commands */
#define MPLP_TRAIT_STATUS_SENSITIVITY                                                                                  \
    12 /**< Context-global: sensitivity amplifier for social-rank cues (unsigned 0..1) */

/* Category 2: Social Trust System */
#define MPLP_TRAIT_TRUST_BIAS 13 /**< Context-global: general tendency to trust (+) or distrust (−) agents */
#define MPLP_TRAIT_SUSPICION_BIAS                                                                                      \
    14 /**< Context-global: baseline suspicion level toward other agents (unsigned 0..1) */
#define MPLP_TRAIT_BETRAYAL_SENSITIVITY                                                                                \
    15 /**< Context-global: sensitivity amplifier for betrayal events (unsigned 0..1) */
#define MPLP_TRAIT_LOYALTY_EXPECTATION                                                                                 \
    16 /**< Context-global: strength of expected reciprocal loyalty (unsigned 0..1) */

/* Category 3: Social Norm Sensitivity (EXHIBITION/MODESTY already covered by traits 3–4) */
#define MPLP_TRAIT_POLITENESS_RESPONSE 17 /**< Context-global: reaction to polite socials (bow, thank, etc.) */
#define MPLP_TRAIT_RUDENESS_RESPONSE 18   /**< Context-global: reaction to rude or insulting socials */

/* Category 4: Social Identity Bias */
#define MPLP_TRAIT_INGROUP_BIAS                                                                                        \
    19 /**< Context-global: preference strength for familiar factions/ingroup (unsigned 0..1) */
#define MPLP_TRAIT_OUTGROUP_AVERSION                                                                                   \
    20 /**< Context-global: avoidance tendency toward unfamiliar agents (unsigned 0..1) */
#define MPLP_TRAIT_NOVEL_AGENT_INTEREST 21 /**< Context-global: curiosity (+) or wariness (−) toward unknown agents */

/* Category 5: Reciprocity System */
#define MPLP_TRAIT_RECIPROCITY_EXPECTATION                                                                             \
    22 /**< Context-global: strength of social exchange norms (unsigned 0..1)                                          \
        */
#define MPLP_TRAIT_GRATITUDE_RESPONSE                                                                                  \
    23 /**< Context-global: tendency to feel and express gratitude for received favors */
#define MPLP_TRAIT_REVENGE_TENDENCY                                                                                    \
    24 /**< Context-global: strength of retaliatory impulse after harm (unsigned 0..1) */
#define MPLP_TRAIT_FORGIVENESS_RATE 25 /**< Context-global: rate of forgiveness after harm events (unsigned 0..1) */

/* Category 6: Empathy System */
#define MPLP_TRAIT_EMPATHY_RESPONSE 26 /**< Context-global: emotional resonance with others (+) or coldness (−) */
#define MPLP_TRAIT_DISTRESS_AVERSION                                                                                   \
    27                                /**< Context-global: aversion to witnessing others' suffering (unsigned 0..1)    \
                                       */
#define MPLP_TRAIT_COMPASSION_BIAS 28 /**< Context-global: moral hesitation bias when causing harm (unsigned 0..1) */

/** Sentinel anchor for context-global MPLP traits (not tied to any single agent). */
#define MPLP_GLOBAL_ANCHOR (-1L)

/* MPLP situational context types for context-aware personality modulation.
 * GLOBAL (0) is the baseline; contexts 1-5 store situational modifiers that
 * blend with the global value via effective = global + ctx[n].
 * Context types map to broad interaction categories so that the same trait
 * (e.g. TRUST_BIAS) can grow in one domain while remaining neutral in another.
 */
#define MPLP_CTX_GLOBAL 0 /**< Baseline personality (no situational modifier) */
#define MPLP_CTX_SOCIAL 1 /**< Social / conversational interactions */
#define MPLP_CTX_COMBAT 2 /**< Combat, rescue, and physical conflict */
#define MPLP_CTX_TRADE 3  /**< Trade, theft, and economic exchange */
#define MPLP_CTX_QUEST 4  /**< Quest, mission, betrayal, and deception events */
#define MPLP_CTX_MAGIC 5  /**< Witnessed magical effects (offensive or support) */
#define MPLP_CTX_MAX 6    /**< Total number of context types (array bound) */

/** MALP – Memória Ativa de Longo Prazo (Active Long-Term Memory, RFC-1002) */

/**
 * Single slot in the MALP index cache.
 *
 * The cache maps (agent_id, agent_type) → array index in mob_ai_data.malp[].
 * Using an index (not a pointer) ensures correctness across malp_grow() realloc
 * calls, which may relocate the array.  Empty slots are identified by agent_id == 0.
 */
struct malp_cache_slot {
    long agent_id;  /**< 0 = empty slot (sentinel); same type as malp_entry.agent_id */
    int agent_type; /**< ENTITY_TYPE_PLAYER or ENTITY_TYPE_MOB */
    int malp_idx;   /**< Index into mob_ai_data.malp[] */
};

/**
 * Explicit episodic/semantic memory entry consolidated from high-salience
 * episodes (S >= θ_cons).  Accessible for dialogue and social reasoning.
 * Runtime-only (not saved across reboots), same as episodic buffer.
 */
struct malp_entry {
    long agent_id;         /**< Entity ID (GET_IDNUM for players, char_script_id for mobs; 0=unused) */
    int agent_type;        /**< ENTITY_TYPE_PLAYER, ENTITY_TYPE_MOB or ENTITY_TYPE_MOB_SPECIES */
    mob_vnum agent_vnum;   /**< Mob prototype vnum of the agent (NOBODY if unknown / player) */
    int interaction_type;  /**< INTERACT_* category at consolidation time */
    int major_event;       /**< 1 = major/traumatic event; drives HIGH persistence */
    time_t timestamp;      /**< Wall-clock creation time */
    time_t last_retrieved; /**< Last retrieval (reconsolidation check); 0 = never */
    time_t last_applied;   /**< Last time MALP/MPLP emotion effects were applied for this actor; 0 = never */
    float valence;         /**< Emotional valence −1..+1 (negative = aversive) */
    float first_valence;   /**< First-impression valence: set once on entry creation; never updated
                                (used by anchoring bias to pull projections toward original reaction) */
    float arousal;         /**< Arousal at encoding 0..1 */
    float salience;        /**< Computed salience S ∈ [0,1] at consolidation */
    float intensity;       /**< Current intensity (power-law decayed from salience) */
    int rehearsal;         /**< Re-activation / co-occurrence count */
    int recon_ticks_left;  /**< Reconsolidation window remaining in ticks (0 = closed) */
    int persistence;       /**< MALP_PERSIST_LOW / MEDIUM / HIGH */
};

/**
 * MPLP – Memória Passiva de Longo Prazo (Passive Long-Term Memory, RFC-1002)
 *
 * Implicit trait modifier formed by Hebbian co-occurrence: when the same
 * agent appears rehearsal_threshold times with consistent valence, an MPLP
 * trait is created or incremented.  Never narrated directly; biases
 * approach/avoidance decisions and arousal.
 */
struct mplp_trait {
    long anchor_agent_id;    /**< Anchor agent (0 = context-global) */
    int agent_type;          /**< ENTITY_TYPE_PLAYER or ENTITY_TYPE_MOB */
    int trait_type;          /**< MPLP_TRAIT_AVOIDANCE / APPROACH / AROUSAL_BIAS */
    float magnitude;         /**< Current trait strength 0..1 (power-law decayed from base_magnitude) */
    float base_magnitude;    /**< Encoded strength at last reinforcement; decay reference (never mutated by decay) */
    float ctx[MPLP_CTX_MAX]; /**< Situational modifiers per MPLP_CTX_* context; ctx[0]=GLOBAL unused (always 0) */
    float valence;           /**< Running-average valence −1..+1 */
    int rehearsal_count;     /**< Co-occurrence count (Hebbian accumulator) */
    int persistence;         /**< MALP_PERSIST_LOW / MEDIUM / HIGH */
    time_t last_updated;     /**< Wall-clock time of last Hebbian reinforcement (decay origin) */
};

/**
 * Cognitive Bias parameters for Shadow Timeline projection distortion.
 *
 * These values shape how an NPC distorts projected future events before
 * moral evaluation — modelling systematic psychological biases found in
 * human cognition.
 *
 * Range: 0.0 = no bias, 0.5 = normal human, 1.0 = strong, >1.0 = pathological.
 * Stored per NPC in mob_ai_data.
 */
struct cognitive_biases {
    float confirmation_bias; /**< Favour outcomes matching existing beliefs (MPLP/MALP) */
    float availability_bias; /**< Inflate recent/intense memory projections */
    float attribution_bias;  /**< Blame others' behaviour on personality; excuse self */
    float negativity_bias;   /**< Amplify negative outcomes; dampen positive ones */
    float anchoring_bias;    /**< Persist first-impression distortion regardless of later evidence */
};

struct mob_ai_data {
    struct mob_genetics genetics;       /* Contém todos os genes. */
    struct mob_personality personality; /* Big Five (OCEAN) personality traits - Phase 1: Neuroticism active */
    room_vnum guard_post;               /* O "posto de guarda" para Sentinelas/Lojistas. */
    int duty_frustration_timer;
    int quest_posting_frustration_timer; /* Prevents quest posting after fleeing */
    struct mob_wishlist_item *wishlist;  /* Lista de itens desejados */

    int current_goal;              /* O objetivo atual do mob (ex: GOAL_GOTO_SHOP_TO_SELL). */
    room_rnum goal_destination;    /* A sala de destino do seu objetivo. */
    struct obj_data *goal_obj;     /* O objeto alvo do objetivo */
    mob_rnum goal_target_mob_rnum; /*Falar com quem?*/
    obj_vnum goal_item_vnum;       /* VNUM do item alvo para compra/quest */
    int goal_timer;                /* Contador para evitar ficar preso no mesmo objetivo */

    /* Fields for storing original goal when collecting keys */
    int original_goal;              /* The goal to return to after key collection */
    room_rnum original_destination; /* Original destination to return to */
    struct obj_data *original_obj;  /* Original object goal */
    mob_rnum original_target_mob;   /* Original target mob */
    obj_vnum original_item_vnum;    /* Original item vnum */

    int reputation;          /* Reputação do mob para quests (0-100) */
    qst_vnum current_quest;  /* Quest ativa atual do mob (se houver) */
    int quest_timer;         /* Timer para a quest atual */
    int quest_counter;       /* Contador de progresso da quest */
    long escort_mob_id;      /* script id do mob sendo escoltado (AQ_MOB_ESCORT), NOBODY se nenhum */
    int escort_retry_timer;  /* Ticks até poder pedir escolta de novo (ex.: sem rota até o destino) */
    int on_foot_route_timer; /* Ticks preferindo rotas a pé (sem barco/voo para água funda ou ar) */

    /* Emotion system for contextual behavior (0-100 scale) */
    /* Basic emotions */
    int emotion_fear;      /* Fear level - affects fleeing, cautious behavior (relates to wimpy_tendency) */
    int emotion_anger;     /* Anger level - affects aggressive socials, attacking */
    int emotion_happiness; /* Happiness level - affects positive socials */
    int emotion_sadness;   /* Sadness level - affects withdrawn behavior */

    /* Social emotions */
    int emotion_friendship; /* Friendship level towards nearby entities (relates to group_tendency) */
    int emotion_love;       /* Love/affection level - affects protective behavior */
    int emotion_trust;      /* Trust level - affects trade, following (relates to trade_tendency, follow_tendency) */
    int emotion_loyalty;    /* Loyalty to group/master - affects group cohesion */

    /* Motivational emotions */
    int emotion_curiosity; /* Curiosity level - affects exploration, quest acceptance (relates to adventurer_tendency,
                              quest_tendency) */
    int emotion_greed;     /* Greed/desire - affects looting, hoarding (relates to loot_tendency) */
    int emotion_pride;     /* Pride level - affects reputation-based behavior, refusal to flee */

    /* Empathic emotions */
    int emotion_compassion; /* Compassion/empathy - affects healing, helping (relates to healing_tendency) */
    int emotion_envy;       /* Envy level - affects desire for others' possessions */

    /* Arousal emotions */
    int emotion_courage;    /* Courage level - opposite of fear (relates to brave_prevalence) */
    int emotion_excitement; /* Excitement/restlessness - affects roaming, activity (relates to roam_tendency) */

    /* Negative/aversive emotions */
    int emotion_disgust;     /* Disgust level - reactions to inappropriate/repulsive actions */
    int emotion_shame;       /* Shame/embarrassment level - for unwanted/degrading situations */
    int emotion_pain;        /* Pain level - physical suffering from violent actions */
    int emotion_horror;      /* Horror level - extreme fear/revulsion to disturbing acts */
    int emotion_humiliation; /* Humiliation level - degradation and loss of dignity */

    /* Emotional profile type for personality consistency */
    int emotional_profile; /* Emotional profile type (EMOTION_PROFILE_*) - affects baseline emotions */

    /* Overall mood system - derived from emotion averages, affects all interactions */
    int overall_mood; /* Current overall mood (-100 to +100): negative=bad mood, positive=good mood */
    int mood_timer;   /* Timer for periodic mood updates (updated every few ticks) */

    /* Extreme emotional state timers - for temporary affects */
    int berserk_timer;    /* Berserk rage state timer (extra attack, +damage, -accuracy) */
    int paralyzed_timer;  /* Paralyzed by fear timer */
    int regulation_timer; /* Cooldown between emotional self-regulation behaviors (ticks) */

    /* Weather adaptation system - for advanced weather effects */
    int weather_exposure_hours;      /* Hours exposed to current weather type (for adaptation) */
    int last_weather_sky;            /* Last sky condition experienced */
    int seasonal_affective_trait;    /* SAD susceptibility: 0=none, 1-100=severity */
    int preferred_weather_sky;       /* Favorite sky condition (or -1 if none) */
    int preferred_temperature_range; /* Favorite temp range: 0=very cold, 1=cold, 2=comfortable, 3=hot, 4=very hot,
                                        -1=none */
    int native_climate;              /* Native climate: 0=temperate, 1=rainy, 2=tropical, 3=arctic, 4=desert,
                                        -1=neutral */

    /* Temporary Quest Master functionality */
    bool is_temp_questmaster; /* True if this mob is acting as temporary quest master */
    qst_vnum *temp_quests;    /* Array of quest vnums this mob is managing temporarily */
    int num_temp_quests;      /* Number of temporary quests managed */
    int max_temp_quests;      /* Maximum temporary quests this mob can manage */

    /* Emotion memory system - tracks recent interactions for persistent relationships */
    struct emotion_memory memories[EMOTION_MEMORY_SIZE]; /* Circular buffer of passive memories (received/witnessed) */
    int memory_index; /* Current position in passive circular buffer (0 to EMOTION_MEMORY_SIZE-1) */

    /* Active emotion memory - records actions performed by this mob (actor perspective) */
    struct emotion_memory
        active_memories[EMOTION_MEMORY_SIZE]; /* Circular buffer of active memories (performed actions) */
    int active_memory_index; /* Current position in active circular buffer (0 to EMOTION_MEMORY_SIZE-1) */

    /* Shadow Timeline - Cognitive capacity for future simulation (RFC-0001) */
    int cognitive_capacity; /* Available cognitive capacity for projections (0-1000) */

    /* Shadow Timeline - Adaptive Feedback System */
    int last_predicted_score;    /* Score predicted for chosen action (-100 to 100) */
    int last_hp_snapshot;        /* HP before action execution */
    int last_real_score;         /* Last evaluated real outcome (-100 to 100) */
    bool last_outcome_obvious;   /* Whether the last outcome was obvious/predictable */
    int recent_prediction_error; /* 0–100 smoothed novelty */
    int attention_bias;          /* -50 to +50 long-term adaptation */
    int last_chosen_action_type; /* Type of last Shadow Timeline action (SHADOW_ACTION_* or -1) */
    int action_repetition_count; /* Consecutive ticks the same action type was chosen (0 = unknown) */

    /* 4D Relational Decision Space - Emotional Profile projection layer */
    /* personal_drift[axis][emotion]: bounded deviation from profile baseline (±PERSONAL_DRIFT_MAX_PCT%) */
    float personal_drift[DECISION_SPACE_DIMS][20]; /* [axis 0..3][EMOTION_TYPE_* 0..19] */
    struct emotion_4d_state last_4d_state;         /* Most recently computed 4D projection */

    /* 4D target hysteresis: persist the idle fallback target across ticks to prevent
     * oscillation when multiple valid candidates share the same room.
     * The combat target (FIGHTING) always takes priority and resets these fields. */
    long last_4d_target_id;  /* Entity ID of the last idle fallback target (0 = none) */
    int last_4d_target_type; /* ENTITY_TYPE_PLAYER or ENTITY_TYPE_MOB */

    /* Helplessness accumulator - combat futility detection (not an emotion, not player-facing) */
    float helplessness;         /* 0.0-100.0: accumulated combat ineffectiveness */
    int combat_damage_dealt;    /* damage dealt this combat round (reset each round) */
    int combat_damage_received; /* damage received this combat round (reset each round) */

    /* SEC – Sistema de Emoções Concorrentes */
    struct sec_state sec;         /* Current SEC emotional state (written only by sec.c) */
    struct sec_baseline sec_base; /* Personality baseline for passive decay */

    /* MALP/MPLP – Long-term emotional memory (RFC-1002) */
    struct malp_entry *malp; /**< Dynamic array of explicit long-term memory entries */
    int malp_count;          /**< Number of active MALP entries */
    struct mplp_trait *mplp; /**< Dynamic array of implicit trait entries */
    int mplp_count;          /**< Number of active MPLP traits */

    /* MALP index cache — maps (agent_id, agent_type) → malp[] index for O(1) lookups.
     * Eliminates the O(malp_count) linear scans in consolidator_tick (hot path, runs
     * 40 times per consolidation) and in the gossip cooldown check.
     * Uses open-addressing with linear probing; capacity is always a power of 2.
     * The cache is invalidated (cleared) whenever entries shift (compaction or prune). */
    struct malp_cache_slot *malp_cache; /**< Open-addressing hash table; NULL until first use */
    int malp_cache_cap;                 /**< Capacity in slots (power of 2); 0 = not allocated */

    /* Cognitive Bias Module – Shadow Timeline projection distortion parameters */
    struct cognitive_biases biases; /**< Per-NPC cognitive bias strengths (0.0–1.0+) */

    /* Availability-bias cache – updated by malp_decay_tick(); read O(1) by shadow scoring.
     * Stores the highest (recency × intensity × arousal_amp) across all MALP entries so
     * that shadow_score_projections() never needs to scan the MALP array for this value. */
    float cached_avail_factor; /**< Pre-computed availability heuristic factor [0, 1] */

    /* Gossip rate limiter: timestamp of the last time this mob gossiped (as source).
     * try_social_gossip() checks this O(1) before the expensive O(malp_count)
     * topic-selection scan to prevent a single mob from gossiping every tick. */
    time_t last_gossiped; /**< Wall-clock time of last outgoing gossip event (0 = never) */
};

/**
 * Estrutura para ajudar a IA a planear uma troca de equipamento.
 */
struct mob_upgrade_plan {
    struct obj_data *item_to_equip; /* O item a ser equipado. */
    struct obj_data *container;     /* De que contentor o item deve ser tirado (NULL se do inventário). */
    int wear_pos;                   /* Onde o item será equipado. */
    int improvement_score;          /* A pontuação de melhoria desta troca. */
};

/* char-related structures */
/** Memory structure used by NPCs to remember specific PCs. */
struct memory_rec_struct {
    long id;                        /**< The PC id to remember. */
    struct memory_rec_struct *next; /**< Next PC to remember */
};

/** memory_rec_struct typedef */
typedef struct memory_rec_struct memory_rec;

/** This structure is purely intended to be an easy way to transfer and return
 * information about time (real or mudwise). */
struct time_info_data {
    int hours;   /**< numeric hour */
    int day;     /**< numeric day */
    int month;   /**< numeric month */
    sh_int year; /**< numeric year */
};

/** Player specific time information. */
struct time_data {
    time_t birth; /**< Represents the PCs birthday, used to calculate age. */
    time_t logon; /**< Time of the last logon, used to calculate time played */
    int played;   /**< This is the total accumulated time played in secs */
};

/* Group Data Struct */
struct group_data {
    struct char_data *leader;
    struct list_data *members;
    int group_flags;

    /* Group moral dynamics tracking */
    int moral_reputation;       /* Group moral reputation (0-100) affects inter-group interactions */
    int collective_guilt_count; /* Number of collective guilty actions */
    int collective_good_count;  /* Number of collective moral actions */
    time_t last_moral_action;   /* Timestamp of last group moral action */
};

/** The pclean_criteria_data is set up in config.c and used in db.c to determine
 * the conditions which will cause a player character to be deleted from disk
 * if the automagic pwipe system is enabled (see config.c). */
struct pclean_criteria_data {
    int level; /**< PC level and below to check for deletion */
    int days;  /**< time limit in days, for this level of PC */
};

/** General info used by PC's and NPC's. */
struct char_player_data {
    char passwd[MAX_PWD_LENGTH + 1]; /**< PC's password */
    char *name;                      /**< PC / NPC name */
    char *short_descr;               /**< NPC 'actions' */
    char *long_descr;                /**< PC / NPC look description */
    char *description;               /**< NPC Extra descriptions */
    char *title;                     /**< PC / NPC title */
    byte sex;                        /**< PC / NPC sex */
    byte chclass;                    /**< PC / NPC class */
    byte level;                      /**< PC / NPC level */
    byte incarnations;

    struct time_data time; /**< PC AGE in days */
    ubyte weight;          /**< PC / NPC weight */
    ubyte height;          /**< PC / NPC height */
    int fit;
};

/** Character abilities. Different instances of this structure are used for
 * both inherent and current ability scores (like when poison affects the
 * player strength). */
struct char_ability_data {
    sbyte str;     /**< Strength.  */
    sbyte str_add; /**< Strength multiplier if str = 18. Usually from 0 to 100 */
    sbyte intel;   /**< Intelligence */
    sbyte wis;     /**< Wisdom */
    sbyte dex;     /**< Dexterity */
    sbyte con;     /**< Constitution */
    sbyte cha;     /**< Charisma */
};

/** Character 'points', or health statistics. */
struct char_point_data {
    sh_int mana;     /**< Current mana level  */
    sh_int max_mana; /**< Max mana level */
    sh_int hit;      /**< Curent hit point, or health, level */
    sh_int max_hit;  /**< Max hit point, or health, level */
    sh_int move;     /**< Current move point, or stamina, level */
    sh_int max_move; /**< Max move point, or stamina, level */
    sh_int breath;
    sh_int max_breath;
    /** Current armor class. Internal use goes from -100 (totally armored) to
     * 100 (totally naked). Externally expressed as -10 (totally armored) to
     * 10 (totally naked). Currently follows the old and decrepit Advanced
     * Dungeons and Dragons method of dealing with character defense, or
     * Armor class. */
    sh_int armor;
    int gold;      /**< Current gold carried on character */
    int bank_gold; /**< Gold the char has in a bank account	*/
    long exp;      /**< The experience points, or value, of the character. */

    sbyte hitroll; /**< Any bonus or penalty to the hit roll */
    sbyte damroll; /**< Any bonus or penalty to the damage roll */
};

/** char_special_data_saved: specials which both a PC and an NPC have in
 * common, but which must be saved to the players file for PC's. */
struct char_special_data_saved {
    int alignment;                 /**< -1000 (evil) to 1000 (good) range. */
    long idnum;                    /**< PC's idnum; -1 for mobiles. */
    int act[PM_ARRAY_MAX];         /**< act flags for NPC's; player flag for PC's */
    int affected_by[AF_ARRAY_MAX]; /**< Bitvector for spells/skills affected by */
    sh_int apply_saving_throw[5];  /**< Saving throw (Bonuses)		*/
};

/** Special playing constants shared by PCs and NPCs which aren't in pfile */
struct char_special_data {
    struct char_data *fighting;          /**< Target of fight; else NULL */
    struct char_data *hunting;           /**< Target of NPC hunt; else NULL */
    struct obj_data *furniture;          /**< Object being sat on/in; else NULL */
    struct char_data *next_in_furniture; /**< Next person sitting, else NULL */

    byte position; /**< Standing, fighting, sleeping, etc. */

    int carry_weight; /**< Carried weight */
    byte carry_items; /**< Number of items carried */
    int timer;        /**< Timer for update */

    struct char_special_data_saved saved; /**< Constants saved for PCs. */
};

/** Data only needed by PCs, and needs to be saved to disk. */
struct player_special_data_saved {
    byte skills[MAX_SKILLS + 1]; /**< Character skills. */
    int wimp_level;              /**< Below this # of hit points, flee! */
    byte freeze_level;           /**< Level of god who froze char, if any */
    sh_int invis_level;          /**< level of invisibility */
    room_vnum load_room;         /**< Which room to load PC into */
    room_vnum hometown;
    int pref[PR_ARRAY_MAX];                /**< preference flags */
    ubyte bad_pws;                         /**< number of bad login attempts */
    sbyte conditions[3];                   /**< Drunk, hunger, and thirst */
    struct txt_block *comm_hist[NUM_HIST]; /**< Communication history */
    ubyte page_length;                     /**< Max number of rows of text to send at once */
    ubyte screen_width;                    /**< How wide the display page is */
    int spells_to_learn;                   /**< Remaining number of practice sessions */
    int olc_zone;                          /**< Current olc permissions */
    int questpoints;                       /**< Number of quest points earned */
    qst_vnum *completed_quests;            /**< Quests completed              */
    int num_completed_quests;              /**< Number completed              */
    int current_quest;                     /**< vnum of current quest         */
    int quest_time;                        /**< time left on current quest    */
    int quest_counter;                     /**< Count of targets left to get  */
    long escort_mob_id;                    /**< ID of mob being escorted      */
    long bounty_target_id;                 /**< ID of specific mob for bounty quest */
    time_t lastmotd;                       /**< Last time player read motd */
    time_t lastnews;                       /**< Last time player read news */

    int num_death;        /* Number of deaths			 */
    int num_traps;        /* Number of walked death traps		 */
    int num_incarnations; /* Number of incarnations		 */

    int karma;
    int reputation;                                 /**< Player reputation (0-100) for quest system */
    time_t last_reputation_gain;                    /**< Last time reputation was gained (anti-exploit) */
    long last_give_recipient_id;                    /**< ID of last character given to (anti-exploit) */
    int was_class[RM_ARRAY_MAX];                    /**< array of remorted classes */
    int class_history[100];                         /**< chronological sequence of classes (class numbers) */
    int retained_skills[MAX_SKILLS + 1];            /**< skills retained from previous incarnations */
    int retained_skill_incarnation[MAX_SKILLS + 1]; /**< which incarnation each retained skill came from */
};

/** Specials needed only by PCs, not NPCs.  Space for this structure is
 * not allocated in memory for NPCs, but it is for PCs and the portion
 * of it labelled 'saved' is saved in the players file. */
struct player_special_data {
    struct player_special_data_saved saved; /**< Information to be saved. */

    char *poofin;               /**< Description displayed to room on arrival of a god. */
    char *poofout;              /**< Description displayed to room at a god's exit. */
    struct alias_data *aliases; /**< Command aliases			*/
    long last_tell;             /**< idnum of PC who last told this PC, used to reply */
    void *last_olc_targ;        /**< ? Currently Unused ? */
    int last_olc_mode;          /**< ? Currently Unused ? */
    char *host;                 /**< Resolved hostname, or ip, for player. */
    int buildwalk_sector;       /**< Default sector type for buildwalk */
    room_rnum appeared_room;    /**< Room where player used appear; NOWHERE if not appeared. */
};

/** Special data used by NPCs, not PCs */
struct mob_special_data {
    memory_rec *memory;      /**< List of PCs to remember */
    byte attack_type;        /**< The primary attack type (bite, sting, hit, etc.) */
    byte default_pos;        /**< Default position (standing, sleeping, etc.) */
    byte damnodice;          /**< The number of dice to roll for damage */
    byte damsizedice;        /**< The size of each die rolled for damage. */
    room_rnum appeared_room; /**< Room where NPC used appear; NOWHERE if not appeared (transient). */
};

/** An affect structure. */
struct affected_type {
    sh_int spell;                /**< The spell that caused this */
    sh_int duration;             /**< For how long its effects will last      */
    sbyte modifier;              /**< Added/subtracted to/from apropriate ability     */
    sh_int location;             /**< Tells which ability to change(APPLY_XXX). */
    int bitvector[AF_ARRAY_MAX]; /**< Tells which bits to set (AFF_XXX). */

    struct affected_type *next; /**< The next affect in the list of affects. */
};

/** The list element that makes up a list of characters following this
 * character. */
struct follow_type {
    struct char_data *follower; /**< Character directly following. */
    struct follow_type *next;   /**< Next character following. */
};

/** Master structure for PCs and NPCs. */
struct char_data {
    int pfilepos;          /**< PC playerfile pos and id number */
    mob_rnum nr;           /**< NPC real instance number */
    room_rnum in_room;     /**< Current location (real room number) */
    room_rnum was_in_room; /**< Previous location for linkdead people  */
    int wait;              /**< wait for how many loops before taking action. */

    struct char_player_data player;              /**< General PC/NPC data */
    struct char_ability_data real_abils;         /**< Abilities without modifiers */
    struct char_ability_data aff_abils;          /**< Abilities with modifiers */
    struct char_point_data points;               /**< Point/statistics */
    struct char_special_data char_specials;      /**< PC/NPC specials	  */
    struct player_special_data *player_specials; /**< PC specials		  */
    struct mob_special_data mob_specials;        /**< NPC specials		  */

    struct affected_type *affected;        /**< affected by what spells    */
    struct obj_data *equipment[NUM_WEARS]; /**< Equipment array            */

    struct obj_data *carrying;    /**< List head for objects in inventory */
    struct descriptor_data *desc; /**< Descriptor/connection info; NPCs = NULL */

    long script_id;                       /**< used by DG triggers - fetch only with char_script_id() */
    struct trig_proto_list *proto_script; /**< list of default triggers */
    struct script_data *script;           /**< script info for the object */
    struct script_memory *memory;         /**< for mob memory triggers */

    struct char_data *next_in_room;  /**< Next PC in the room */
    struct char_data *next;          /**< Next char_data in the room */
    struct char_data *next_fighting; /**< Next in line to fight */
    struct char_data *next_listener; /**< Next char in listener list */

    struct follow_type *followers; /**< List of characters following */
    struct char_data *master;      /**< List of character being followed */

    struct group_data *group; /**< Character's Group */

    long pref;              /**< unique session id */
    room_rnum listening_to; /**< Room number being listened to */

    struct list_data *events;
    struct str_plrspells *plrspells;
    struct mob_ai_data *ai_data; /* Genética do mob (para evolução) */
};

/** descriptor-related structures */
struct txt_block {
    char *text;             /**< ? */
    int aliased;            /**< ? */
    struct txt_block *next; /**< ? */
};

/** ? */
struct txt_q {
    struct txt_block *head; /**< ? */
    struct txt_block *tail; /**< ? */
};

/** Master structure players. Holds the real players connection to the mud.
 * An analogy is the char_data is the body of the character, the descriptor_data
 * is the soul. */
struct descriptor_data {
    socket_t descriptor;               /**< file descriptor for socket */
    char host[HOST_LENGTH + 1];        /**< hostname */
    byte bad_pws;                      /**< number of bad pw attemps this login */
    byte idle_tics;                    /**< tics idle at password prompt		*/
    int connected;                     /**< mode of 'connectedness'		*/
    int desc_num;                      /**< unique num assigned to desc		*/
    time_t login_time;                 /**< when the person connected		*/
    char *showstr_head;                /**< for keeping track of an internal str	*/
    char **showstr_vector;             /**< for paging through texts		*/
    int showstr_count;                 /**< number of pages to page through	*/
    int showstr_page;                  /**< which page are we currently showing?	*/
    char **str;                        /**< for the modify-str system		*/
    char *backstr;                     /**< backup string for modify-str system	*/
    size_t max_str;                    /**< maximum size of string in modify-str	*/
    long mail_to;                      /**< name for mail system			*/
    int has_prompt;                    /**< is the user at a prompt?             */
    char inbuf[MAX_RAW_INPUT_LENGTH];  /**< buffer for raw input		*/
    char last_input[MAX_INPUT_LENGTH]; /**< the last input			*/
    char small_outbuf[SMALL_BUFSIZE];  /**< standard output buffer		*/
    char *output;                      /**< ptr to the current output buffer	*/
    char **history;                    /**< History of commands, for ! mostly.	*/
    int history_pos;                   /**< Circular array position.		*/
    int bufptr;                        /**< ptr to end of current output		*/
    int bufspace;                      /**< space left in the output buffer	*/
    struct txt_block *large_outbuf;    /**< ptr to large buffer, if we need it */
    struct txt_q input;                /**< q of unprocessed input		*/
    struct char_data *character;       /**< linked to char			*/
    struct char_data *original;        /**< original char if switched		*/
    struct descriptor_data *snooping;  /**< Who is this char snooping	*/
    struct descriptor_data *snoop_by;  /**< And who is snooping this char	*/
    struct descriptor_data *next;      /**< link to next descriptor		*/
    struct oasis_olc_data *olc;        /**< OLC info */
    protocol_t *pProtocol;             /**< Kavir plugin */
    bool ai_bridge;                    /**< Connection authenticated as the AI agent bridge */

    struct list_data *events;

    /* Pending quest acceptance */
    qst_vnum pending_quest_vnum;           /**< Quest vnum waiting for confirmation */
    struct char_data *pending_questmaster; /**< Questmaster for pending quest */
};

/* other miscellaneous structures */
/** Fight message display. This structure is used to hold the information to
 * be displayed for every different violent hit type. */
struct msg_type {
    char *attacker_msg; /**< Message displayed to attecker. */
    char *victim_msg;   /**< Message displayed to victim. */
    char *room_msg;     /**< Message displayed to rest of players in room. */
};

/** An entire message structure for a type of hit or spell or skill. */
struct message_type {
    struct msg_type die_msg;   /**< Messages for death strikes. */
    struct msg_type miss_msg;  /**< Messages for missed strikes. */
    struct msg_type hit_msg;   /**< Messages for a succesful strike. */
    struct msg_type god_msg;   /**< Messages when trying to hit a god. */
    struct message_type *next; /**< Next set of messages. */
};

/** Head of list of messages for an attack type. */
struct message_list {
    int a_type;               /**< The id of this attack type. */
    int number_of_attacks;    /**< How many attack messages to chose from. */
    struct message_type *msg; /**< List of messages.			*/
};

/** Social message data structure. */
struct social_messg {
    int act_nr;              /**< The social id. */
    char *command;           /**< The command to activate (smile, wave, etc.) */
    char *sort_as;           /**< Priority of social sorted by this. */
    int hide;                /**< If true, and target can't see actor, target doesn't see */
    int min_victim_position; /**< Required Position of victim */
    int min_char_position;   /**< Required Position of char */
    int min_level_char;      /**< Minimum PC level required to use this social. */

    /* No argument was supplied */
    char *char_no_arg;   /**< Displayed to char when no argument is supplied */
    char *others_no_arg; /**< Displayed to others when no arg is supplied */

    /* An argument was there, and a victim was found */
    char *char_found;   /**< Display to char when arg is supplied */
    char *others_found; /**< Display to others when arg is supplied */
    char *vict_found;   /**< Display to target arg */

    /* An argument was there, as well as a body part, and a victim was found */
    char *char_body_found;   /**< Display to actor */
    char *others_body_found; /**< Display to others */
    char *vict_body_found;   /**< Display to target argument */

    /* An argument was there, but no victim was found */
    char *not_found; /**< Display when no victim is found */

    /* The victim turned out to be the character */
    char *char_auto;   /**< Display when self is supplied */
    char *others_auto; /**< Display to others when self is supplied */

    /* If the char cant be found search the char's inven and do these: */
    char *char_obj_found;   /**< Social performed on object, display to char */
    char *others_obj_found; /**< Social performed on object, display to others */
};

/** Describes bonuses, or negatives, applied to thieves skills. In practice
 * this list is tied to the character's dexterity attribute. */
struct dex_skill_type {
    sh_int p_pocket; /**< Alters the success rate of pick pockets */
    sh_int p_locks;  /**< Alters the success of pick locks */
    sh_int traps;    /**< Historically alters the success of trap finding. */
    sh_int sneak;    /**< Alters the success of sneaking without being detected */
    sh_int hide;     /**< Alters the success of hiding out of sight */
    sh_int seize;
};

/** Describes the bonuses applied for a specific value of a character's
 * dexterity attribute. */
struct dex_app_type {
    sh_int reaction;  /**< Historically affects reaction savings throws. */
    sh_int miss_att;  /**< Historically affects missile attacks */
    sh_int defensive; /**< Alters character's inherent armor class */
};

/** Describes the bonuses applied for a specific value of a character's
 * strength attribute. */
struct str_app_type {
    sh_int tohit;   /**< To Hit (THAC0) Bonus/Penalty        */
    sh_int todam;   /**< Damage Bonus/Penalty                */
    sh_int carry_w; /**< Maximum weight that can be carrried */
    sh_int wield_w; /**< Maximum weight that can be wielded  */
};

/** Describes the bonuses applied for a specific value of a character's
 * wisdom attribute. */
struct wis_app_type {
    byte bonus; /**< how many practices player gains per lev */
};

/** Describes the bonuses applied for a specific value of a character's
 * intelligence attribute. */
struct int_app_type {
    byte learn; /**< how many % a player learns a spell/skill */
};

/** Describes the bonuses applied for a specific value of a
 * character's constitution attribute. */
struct con_app_type {
    sh_int hitp; /**< Added to a character's new MAXHP at each new level. */
};

struct weapon_prof_data {
    sh_int to_hit;
    sh_int to_dam;
    sh_int to_ac;
    sh_int num_of_attacks;
};

struct nighthammer_data {
    sh_int to_hit;
    sh_int to_dam;
    sh_int to_ac;
};

/** Stores, and used to deliver, the current weather information
 * in the mud world. */
struct weather_data {
    int temperature;                  /* Temperatura atual (°C) */
    int temp_diff;                    /* Variação de temperatura */
    int pressure;                     /* Pressão atmosférica (hPa - Mb) */
    int press_diff;                   /* Variação da pressão */
    float humidity;                   /* Umidade relativa (%) */
    float winds;                      /* Velocidade do vento (m/s) */
    int sky;                          /* Estado do céu (claro, nublado, chovendo, etc.) */
    int before;                       /* Estado anterior do céu */
    int sunlight;                     /* Intensidade da luz solar */
    float mana_density_boost;         /* Boost temporário de densidade mágica (Control Weather) */
    time_t mana_density_boost_expire; /* Quando o boost expira */
};

/** Element in monster and object index-tables.
 NOTE: Assumes sizeof(mob_vnum) >= sizeof(obj_vnum) */
struct index_data {
    mob_vnum vnum; /**< virtual number of this mob/obj   */
    int number;    /**< number of existing units of this mob/obj  */
    /** Point to any SPECIAL function assoicated with mob/obj.
     * Note: These are not trigger scripts. They are functions hard coded in
     * the source code. */
    SPECIAL(*func);

    char *farg;              /**< String argument for special function. */
    struct trig_data *proto; /**< Points to the trigger prototype. */
};

/** Master linked list for the mob/object prototype trigger lists. */
struct trig_proto_list {
    int vnum;                     /**< vnum of the trigger   */
    struct trig_proto_list *next; /**< next trigger          */
};

struct guild_info_type {
    int pc_class;
    room_vnum guild_room;
    int direction;
};

/** Happy Hour Data */
struct happyhour {
    int qp_rate;
    int exp_rate;
    int gold_rate;
    int ticks_left;
};

/** structure for list of recent players (see 'recent' command) */
struct recent_player {
    int vnum;                   /* The ID number for this instance */
    char name[MAX_NAME_LENGTH]; /* The char name of the player     */
    bool new_player;            /* Is this a new player?           */
    bool copyover_player;       /* Is this a player that was on during the last copyover? */
    time_t time;                /* login time                      */
    char host[HOST_LENGTH + 1]; /* Host IP address                 */
    struct recent_player *next; /* Pointer to the next instance    */
};

/* Config structs */

/** The game configuration structure used for configurating the game play
 * variables. */
struct game_data {
    int pk_allowed;          /**< Is player killing allowed?    */
    int pt_allowed;          /**< Is player thieving allowed?   */
    int level_can_shout;     /**< Level player must be to shout.   */
    int holler_move_cost;    /**< Cost to holler in move points.    */
    int tunnel_size;         /**< Number of people allowed in a tunnel.*/
    int max_exp_gain;        /**< Maximum experience gainable per kill.*/
    int max_exp_loss;        /**< Maximum experience losable per death.*/
    int max_npc_corpse_time; /**< Num tics before NPC corpses decompose*/
    int max_pc_corpse_time;  /**< Num tics before PC corpse decomposes.*/
    int idle_void;           /**< Num tics before PC sent to void(idle)*/
    int idle_rent_time;      /**< Num tics before PC is autorented.   */
    int idle_max_level;      /**< Level of players immune to idle.     */
    int dts_are_dumps;       /**< Should items in dt's be junked?   */
    int load_into_inventory; /**< Objects load in immortals inventory. */
    int track_through_doors; /**< Track through doors while closed?    */
    int no_mort_to_immort;   /**< Prevent mortals leveling to imms?    */
    int disp_closed_doors;   /**< Display closed doors in autoexit?    */
    int diagonal_dirs;       /**< Are there 6 or 10 directions? */
    int map_option;          /**< MAP_ON, MAP_OFF or MAP_IMM_ONLY      */
    int map_size;            /**< Default size for map command         */
    int minimap_size;        /**< Default size for mini-map (automap)  */
    int script_players;      /**< Is attaching scripts to players allowed? */
    int fit_evolve;
    int weather_affects_spells;  /**< Does weather affect spell effectiveness? */
    int school_weather_affects;  /**< Does weather affect spells based on school? */
    int max_pathfind_iterations; /**< Maximum iterations for advanced pathfinding */
    int max_zone_path;           /**< Maximum zones in a pathfinding path */
    int max_house_objs;          /**< Maximum objects allowed in player houses */

    char *OK;       /**< When player receives 'Okay.' text.    */
    char *HUH;      /**< 'Huh!?!'                              */
    char *NOPERSON; /**< 'No one by that name here.'           */
    char *NOEFFECT; /**< 'Nothing seems to happen.'            */
};

/** The rent and crashsave options. */
struct crash_save_data {
    int free_rent;          /**< Should the MUD allow rent for free?   */
    int max_obj_save;       /**< Max items players can rent.           */
    int min_rent_cost;      /**< surcharge on top of item costs.       */
    int auto_save;          /**< Does the game automatically save ppl? */
    int autosave_time;      /**< if auto_save=TRUE, how often?         */
    int crash_file_timeout; /**< Life of crashfiles and idlesaves.     */
    int rent_file_timeout;  /**< Lifetime of normal rent files in days */
};

/** Important room numbers. This structure stores vnums, not real array
 * numbers. */
struct room_numbers {
    room_vnum newbie_start_room; /**< vnum of room that mortals enter at.  */
    room_vnum immort_start_room; /**< vnum of room that immorts enter at.  */
    room_vnum frozen_start_room; /**< vnum of room that frozen ppl enter.  */
    room_vnum donation_room_1;   /**< vnum of donation room #1.            */
    room_vnum donation_room_2;   /**< vnum of donation room #2.            */
    room_vnum donation_room_3;   /**< vnum of donation room #3.            */
    room_vnum donation_room_4;   /**< vnum of donation room #4.            */
    room_vnum dead_start_room;
    room_vnum hometown_1;
    room_vnum hometown_2;
    room_vnum hometown_3;
    room_vnum hometown_4;
    room_vnum ress_room_1;
    room_vnum ress_room_2;
    room_vnum ress_room_3;
    room_vnum ress_room_4;
    room_vnum dt_warehouse_room; /**< vnum of death trap object warehouse. */
};

/** Operational game variables. */
struct game_operation {
    ush_int DFLT_PORT;        /**< The default port to run the game.  */
    char *DFLT_IP;            /**< Bind to all interfaces.     */
    char *DFLT_DIR;           /**< The default directory (lib).    */
    char *LOGNAME;            /**< The file to log messages to.    */
    int max_playing;          /**< Maximum number of players allowed. */
    int max_filesize;         /**< Maximum size of misc files.   */
    int max_bad_pws;          /**< Maximum number of pword attempts.  */
    int siteok_everyone;      /**< Everyone from all sites are SITEOK.*/
    int nameserver_is_slow;   /**< Is the nameserver slow or fast?   */
    int use_new_socials;      /**< Use new or old socials file ?      */
    int auto_save_olc;        /**< Does OLC save to disk right away ? */
    char *MENU;               /**< The MAIN MENU.        */
    char *WELC_MESSG;         /**< The welcome message.      */
    char *START_MESSG;        /**< The start msg for new characters.  */
    int medit_advanced;       /**< Does the medit OLC show the advanced stats menu ? */
    int ibt_autosave;         /**< Does "bug resolve" autosave ? */
    int protocol_negotiation; /**< Enable the protocol negotiation system ? */
    int special_in_comm;      /**< Enable use of a special character in communication channels ? */
    int debug_mode;           /**< Current Debug Mode */
};

/** The Autowizard options. */
struct autowiz_data {
    int use_autowiz;     /**< Use the autowiz feature?   */
    int min_wizlist_lev; /**< Minimun level to show on wizlist.  */
};

/** Emotion system configuration. */
struct emotion_config_data {
    /* Visual indicator thresholds */
    int display_fear_threshold;        /**< Min fear level to show (amedrontado) indicator (default: 70) */
    int display_anger_threshold;       /**< Min anger level to show (furioso) indicator (default: 70) */
    int display_happiness_threshold;   /**< Min happiness level to show (feliz) indicator (default: 80) */
    int display_sadness_threshold;     /**< Min sadness level to show (triste) indicator (default: 70) */
    int display_horror_threshold;      /**< Min horror level to show (aterrorizado) indicator (default: 80) */
    int display_pain_threshold;        /**< Min pain level to show (sofrendo) indicator (default: 70) */
    int display_compassion_threshold;  /**< Min compassion level to show (compassivo) indicator (default: 70) */
    int display_courage_threshold;     /**< Min courage level to show (corajoso) indicator (default: 70) */
    int display_curiosity_threshold;   /**< Min curiosity level to show (curioso) indicator (default: 70) */
    int display_disgust_threshold;     /**< Min disgust level to show (enojado) indicator (default: 70) */
    int display_envy_threshold;        /**< Min envy level to show (invejoso) indicator (default: 70) */
    int display_excitement_threshold;  /**< Min excitement level to show (animado) indicator (default: 70) */
    int display_friendship_threshold;  /**< Min friendship level to show (amigavel) indicator (default: 70) */
    int display_greed_threshold;       /**< Min greed level to show (ganancioso) indicator (default: 70) */
    int display_humiliation_threshold; /**< Min humiliation level to show (humilhado) indicator (default: 70) */
    int display_love_threshold;        /**< Min love level to show (apaixonado) indicator (default: 70) */
    int display_loyalty_threshold;     /**< Min loyalty level to show (leal) indicator (default: 70) */
    int display_pride_threshold;       /**< Min pride level to show (orgulhoso) indicator (default: 70) */
    int display_shame_threshold;       /**< Min shame level to show (envergonhado) indicator (default: 70) */
    int display_trust_threshold;       /**< Min trust level to show (confiante) indicator (default: 70) */

    /* Combat flee behavior thresholds */
    int flee_fear_low_threshold;     /**< Low fear threshold for flee modifier (default: 50) */
    int flee_fear_high_threshold;    /**< High fear threshold for flee modifier (default: 70) */
    int flee_courage_low_threshold;  /**< Low courage threshold for flee modifier (default: 50) */
    int flee_courage_high_threshold; /**< High courage threshold for flee modifier (default: 70) */
    int flee_horror_threshold;       /**< Horror threshold for panic flee (default: 80) */

    /* Flee modifier values */
    int flee_fear_low_modifier;     /**< HP% modifier for low fear (default: 10) */
    int flee_fear_high_modifier;    /**< HP% modifier for high fear (default: 15) */
    int flee_courage_low_modifier;  /**< HP% modifier for low courage (default: -10) */
    int flee_courage_high_modifier; /**< HP% modifier for high courage (default: -15) */
    int flee_horror_modifier;       /**< HP% modifier for horror panic (default: 25) */

    /* Pain system thresholds and values */
    int pain_damage_minor_threshold;    /**< Damage % for minor pain (default: 5) */
    int pain_damage_moderate_threshold; /**< Damage % for moderate pain (default: 10) */
    int pain_damage_heavy_threshold;    /**< Damage % for heavy pain (default: 25) */
    int pain_damage_massive_threshold;  /**< Damage % for massive pain (default: 50) */

    int pain_minor_min;    /**< Min pain from minor damage (default: 1) */
    int pain_minor_max;    /**< Max pain from minor damage (default: 5) */
    int pain_moderate_min; /**< Min pain from moderate damage (default: 5) */
    int pain_moderate_max; /**< Max pain from moderate damage (default: 15) */
    int pain_heavy_min;    /**< Min pain from heavy damage (default: 15) */
    int pain_heavy_max;    /**< Max pain from heavy damage (default: 30) */
    int pain_massive_min;  /**< Min pain from massive damage (default: 30) */
    int pain_massive_max;  /**< Max pain from massive damage (default: 50) */

    /* Memory system weights and thresholds */
    int memory_weight_recent;   /**< Weight for very recent memories <5min (default: 10) */
    int memory_weight_fresh;    /**< Weight for fresh memories 5-10min (default: 7) */
    int memory_weight_moderate; /**< Weight for moderate memories 10-30min (default: 5) */
    int memory_weight_old;      /**< Weight for old memories 30-60min (default: 3) */
    int memory_weight_ancient;  /**< Weight for ancient memories >60min (default: 1) */

    int memory_age_recent;   /**< Seconds for recent threshold (default: 300 = 5min) */
    int memory_age_fresh;    /**< Seconds for fresh threshold (default: 600 = 10min) */
    int memory_age_moderate; /**< Seconds for moderate threshold (default: 1800 = 30min) */
    int memory_age_old;      /**< Seconds for old threshold (default: 3600 = 60min) */

    int memory_baseline_offset; /**< Offset for emotion level conversion (default: 50) */

    /* Trading behavior thresholds */
    int trade_trust_high_threshold;      /**< High trust for better shop prices (default: 60) */
    int trade_trust_low_threshold;       /**< Low trust for service refusal (default: 30) */
    int trade_greed_high_threshold;      /**< High greed increases prices (default: 70) */
    int trade_friendship_high_threshold; /**< High friendship gives discounts (default: 70) */

    /* Quest behavior thresholds */
    int quest_curiosity_high_threshold; /**< High curiosity for quest offers (default: 70) */
    int quest_loyalty_high_threshold;   /**< High loyalty for remembering helpers (default: 70) */
    int quest_trust_high_threshold;     /**< High trust for better rewards (default: 60) */
    int quest_trust_low_threshold;      /**< Low trust for quest refusal (default: 30) */

    /* Social initiation thresholds */
    int social_happiness_high_threshold; /**< High happiness for positive socials (default: 70) */
    int social_anger_high_threshold;     /**< High anger for negative socials (default: 70) */
    int social_sadness_high_threshold;   /**< High sadness for withdrawal (default: 70) */
    int social_love_follow_threshold;    /**< Love level for following players (default: 80) */

    /* Group behavior thresholds */
    int group_loyalty_high_threshold;    /**< High loyalty stays in group when hurt (default: 70) */
    int group_loyalty_low_threshold;     /**< Low loyalty abandons when scared (default: 30) */
    int group_friendship_high_threshold; /**< High friendship for joining groups (default: 70) */
    int group_envy_high_threshold;       /**< High envy refuses better-equipped players (default: 70) */

    /* Combat behavior thresholds and modifiers */
    int combat_anger_high_threshold;       /**< High anger for increased attack frequency (default: 70) */
    int combat_anger_damage_bonus;         /**< Damage bonus % from high anger (default: 15) */
    int combat_anger_attack_bonus;         /**< Extra attack chance % from high anger (default: 25) */
    int combat_pain_low_threshold;         /**< Low pain for minor penalties (default: 30) */
    int combat_pain_moderate_threshold;    /**< Moderate pain for significant penalties (default: 50) */
    int combat_pain_high_threshold;        /**< High pain for severe penalties (default: 70) */
    int combat_pain_accuracy_penalty_low;  /**< THAC0 penalty from low pain (default: 1) */
    int combat_pain_accuracy_penalty_mod;  /**< THAC0 penalty from moderate pain (default: 2) */
    int combat_pain_accuracy_penalty_high; /**< THAC0 penalty from high pain (default: 4) */
    int combat_pain_damage_penalty_low;    /**< Damage reduction % from low pain (default: 5) */
    int combat_pain_damage_penalty_mod;    /**< Damage reduction % from moderate pain (default: 10) */
    int combat_pain_damage_penalty_high;   /**< Damage reduction % from high pain (default: 20) */

    /* Emotion decay rate configuration */
    int decay_rate_multiplier;     /**< Global decay rate multiplier 50-200% (default: 100) */
    int extreme_emotion_threshold; /**< Threshold for extreme emotions that decay faster (default: 80) */
    int extreme_decay_multiplier;  /**< Multiplier for extreme emotion decay 100-300% (default: 150) */
    int emotion_max_delta;         /**< Maximum per-call change in adjust_emotion() 1-100 (default: 20) */

    /* Individual emotion decay rates (base values, 0-10 scale) */
    int decay_rate_fear;        /**< Fear decay rate (default: 2) */
    int decay_rate_anger;       /**< Anger decay rate (default: 2) */
    int decay_rate_happiness;   /**< Happiness decay rate (default: 2) */
    int decay_rate_sadness;     /**< Sadness decay rate (default: 2) */
    int decay_rate_pain;        /**< Pain decay rate - faster (default: 4) */
    int decay_rate_horror;      /**< Horror decay rate - medium (default: 3) */
    int decay_rate_disgust;     /**< Disgust decay rate (default: 2) */
    int decay_rate_shame;       /**< Shame decay rate - slower (default: 1) */
    int decay_rate_humiliation; /**< Humiliation decay rate - slower (default: 1) */
    int decay_rate_envy;        /**< Envy decay rate - slower (default: 1) */

    /* Big Five (OCEAN) Personality System - Phase 1: Neuroticism */
    /* Neuroticism gain coefficients (β values) - multiplied by 100 for integer storage */
    /* Actual float value = stored_value / 100.0 */
    int neuroticism_gain_fear;        /**< Fear gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_sadness;     /**< Sadness gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_shame;       /**< Shame gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_humiliation; /**< Humiliation gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_pain;        /**< Pain gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_horror;      /**< Horror gain coefficient β * 100 (default: 40 = 0.40) */
    int neuroticism_gain_disgust;     /**< Disgust gain coefficient β * 100 (default: 25 = 0.25) */
    int neuroticism_gain_envy;        /**< Envy gain coefficient β * 100 (default: 25 = 0.25) */
    int neuroticism_gain_anger;       /**< Anger gain coefficient β * 100 (default: 20 = 0.20) */
    int neuroticism_soft_clamp_k;     /**< Soft saturation constant k (default: 50) */

    /* Big Five (OCEAN) Personality System - Phase 2: Conscientiousness */
    /* Executive control parameters - multiplied by 100 for integer storage */
    /* Actual float value = stored_value / 100.0 */
    int conscientiousness_impulse_control; /**< Impulse control strength γ * 100 (default: 100 = 1.0) */
    int conscientiousness_reaction_delay;  /**< Reaction delay sensitivity β * 100 (default: 100 = 1.0) */
    int conscientiousness_moral_weight;    /**< Moral amplification factor * 100 (default: 100 = 1.0) */
    int conscientiousness_debug;           /**< Debug flag: show executive calculations (default: 0 = OFF) */

    /* Big Five (OCEAN) Personality System - Phase 3: Agreeableness (A) and Extraversion (E) */
    /* SEC emotional modulation coefficients - multiplied by 100 for integer storage */
    /* Actual float value = stored_value / 100.0 */
    /* E_mod = k1*happiness - k2*fear  (capped ±0.10) */
    /* A_mod = k3*happiness - k4*anger (capped ±0.10) */
    int ocean_ae_k1; /**< E modulation: happiness coefficient * 100 (default: 10 = 0.10) */
    int ocean_ae_k2; /**< E modulation: fear coefficient * 100 (default: 10 = 0.10) */
    int ocean_ae_k3; /**< A modulation: happiness coefficient * 100 (default: 10 = 0.10) */
    int ocean_ae_k4; /**< A modulation: anger coefficient * 100 (default: 10 = 0.10) */

    /* Big Five (OCEAN) Personality System - Phase 3: behavioral scale factors */
    /* Stored * 10 (actual float = value / 10.0). Range: 0-500. */
    int ocean_e_social_reward; /**< E social reward gain scale * 10 (default: 100 = 10.0) */
    int ocean_a_aggr_scale;    /**< A aggression initiation resistance scale * 10 (default: 200 = 20.0) */
    int ocean_a_group_scale;   /**< A group cooperation bonus scale * 10 (default: 200 = 20.0) */

    /* Big Five (OCEAN) Personality System - Phase 4: Openness (O) */
    /* Shadow Timeline novelty and exploration coefficients */
    int sec_o_novelty_move_scale;  /**< MOVE score bonus per O unit * 10 (default: 140 = 14.0) */
    int sec_o_novelty_depth_scale; /**< Novelty score pts per repetition step at O=1 (default: 6) */
    int sec_o_novelty_bonus_cap;   /**< Hard cap on novelty bonus in pts (default: 30 = 0.3×MAX) */
    int sec_o_repetition_cap;      /**< Depth at which novelty bonus plateaus (default: 5) */
    int sec_o_repetition_bonus;    /**< Routine-preference bonus at O=0 (default: 15) */
    int sec_o_exploration_base;    /**< Max exploration % chance (% × O_final; default: 20) */
    int sec_o_threat_bias;         /**< O threat-amplification reduction * 100 (default: 40 = 0.40) */

    /* SEC Core tuning parameters */
    int sec_emotion_alpha; /**< Base α-smoothing rate * 100 (default: 40 = 0.40) */
    int sec_wta_threshold; /**< Winner-Takes-All ratio * 100 (default: 60 = 0.60) */

    /* MALP/MPLP long-term memory parameters (RFC-1002) */
    int malp_theta_cons;           /**< Consolidation threshold θ_cons * 100 (default: 65 = 0.65) */
    int malp_recon_window_ticks;   /**< Reconsolidation window in ticks (default: 60) */
    int malp_rehearsal_threshold;  /**< Rehearsal count for MPLP trait formation (default: 3) */
    int malp_limit_per_mob;        /**< Max MALP entries per mob (default: 200) */
    int malp_decay_halflife_std;   /**< Standard MALP intensity half-life in hours (default: 24) */
    int malp_decay_halflife_major; /**< Major-event MALP half-life in hours (default: 72) */
    int mplp_decay_halflife;       /**< MPLP trait half-life in hours (default: 168 = 7 days) */
};

/** Experimental Features configuration. */
struct experimental_data {
    int new_auction_system;        /**< New Auction System enabled?   */
    int experimental_bank_system;  /**< Experimental Bank System enabled?  */
    int mob_contextual_socials;    /**< Mobs perform socials based on reputation/alignment/position? */
    int dynamic_reputation;        /**< Dynamic reputation changes (combat, healing, giving, etc.)? */
    int mob_emotion_social_chance; /**< Probability (%) of mob performing social per emotion tick */
    int mob_emotion_update_chance; /**< Probability (%) of mob updating emotions per emotion tick */
    int weather_affects_emotions;  /**< Weather affects mob emotions? (default: YES) */
    int weather_effect_multiplier; /**< Weather emotion effect multiplier 0-200% (default: 100) */
    int max_mob_posted_quests;     /**< Maximum number of mob-posted autoquests (default: 450) */
    int emotion_alignment_shifts;  /**< Emotions influence alignment over time? (default: NO) */
    int mob_4d_debug;              /**< Log 4D decision-space raw and effective values for debugging (default: NO) */
    int mob_gossip_chance;         /**< Probability (%) of mob gossiping per emotion tick (default: 10) */
    int mob_gossip_cooldown; /**< Seconds between gossip updates for the same listener-target pair (default: 300) */
    int mob_quests_mob_posted_only; /**< Mobs seeking work on their own only take mob-posted quests? (default: YES) */
};

/**
 Main Game Configuration Structure.
 Global variables that can be changed within the game are held within this
 structure. During gameplay, elements within this structure can be altered,
 thus affecting the gameplay immediately, and avoiding the need to recompile
 the code.
 If changes are made to values of the elements of this structure during game
 play, the information will be saved to disk.
 */
struct config_data {
    /** Path to on-disk file where the config_data structure gets written. */
    char *CONFFILE;
    /** In-game specific global settings, such as allowing player killing. */
    struct game_data play;
    /** How is renting, crash files, and object saving handled? */
    struct crash_save_data csd;
    /** Special designated rooms, like start rooms, and donation rooms. */
    struct room_numbers room_nums;
    /** Basic operational settings, like max file sizes and max players. */
    struct game_operation operation;
    /** Autowiz specific settings, like turning it on and minimum level */
    struct autowiz_data autowiz;
    /** Experimental features settings */
    struct experimental_data experimental;
    /** Emotion system configuration */
    struct emotion_config_data emotion_config;
};

#ifdef MEMORY_DEBUG
#    include "zmalloc.h"
#endif

#endif /* _STRUCTS_H_ */
