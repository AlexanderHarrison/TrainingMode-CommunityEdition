#include "events.h"
#include "powershield_osd.h"
#include "savestate.h"
#include "osds.h"
#include "settings_extension.h"
#include "shield_training.h"
#include <stdarg.h>

/////////////////////
// Mod Information //
/////////////////////

static char TM_VersShort[] = TM_VERSSHORT "\n";
static char TM_VersLong[] = TM_VERSLONG "\n";
static char TM_Compile[] = "COMPILED: " __DATE__ " " __TIME__;

////////////////////////
/// Event Defintions ///
////////////////////////

// Lab
static EventMatchData Lab_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc Lab = {
    .tyro_edited = true,
    // Event Name
    .eventName = "Training Lab\n",
    .eventDescription = "Free practice with\ncomplete control.\n",
    .eventFile = "lab",
    .jumpTableIndex = -1,
    .eventCSSFile = "TM/labCSS.dat",
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Lab_MatchData,
};

// L-Cancel Training
static EventMatchData LCancel_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc LCancel = {
    // Event Name
    .eventName = "L-Cancel Training\n",
    .eventDescription = "Practice L-Cancelling on\na stationary CPU.\n",
    .eventFile = "lcancel",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 15,
    .matchData = &LCancel_MatchData,
};

// Ledgedash Training
static EventMatchData Ledgedash_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc Ledgedash = {
    .tyro_edited = true,
    .eventName = "Ledgedash Training\n",
    .eventDescription = "Practice Ledgedashes!\nUse D-Pad to change ledge.\n",
    .eventFile = "ledgedash",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = true,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 15,
    .matchData = &Ledgedash_MatchData,
};

// Wavedash Training
static EventMatchData Wavedash_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc Wavedash = {
    .eventName = "Wavedash Training\n",
    .eventDescription = "Practice timing your wavedash,\na fundamental movement technique.\n",
    .eventFile = "wavedash",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 15,
    .matchData = &Wavedash_MatchData,
};

// TechChase Training
static EventMatchData TechChase_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc TechChase = {
    .tyro_edited = true,
    .eventName = "Techchase Training\n",
    .eventDescription = "Practice chasing techs! A\nuseful tool to extend combos.",
    .eventFile = "techchase",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &TechChase_MatchData,
};

// Ledgechase Training
static EventMatchData LedgeChase_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc LedgeChase = {
    .tyro_edited = true,
    .eventName = "Ledgechase Training\n",
    .eventDescription = "React to ledge options and punish their recovery.\nPause to change ledge chances and CPU actions.",
    .eventFile = "ledgechase",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &LedgeChase_MatchData,
};

// Grab Punish Practice (Doubles)
static EventMatchData GrabPunish_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
/* The VS select picks you, a teammate CPU and an enemy CPU and their team
 * colors; TM/grabpunishCSS.dat keeps exactly one CPU on your team there, and
 * TwoVsOne_PrepareMatch makes the match the same way. */
EventDesc GrabPunish = {
    .tyro_edited = true,
    .eventName = "Grab Punish Practice\n",
    .eventDescription = "Your teammate grabs the enemy. Punish them\nbefore they mash out, without hitting your teammate!",
    .eventFile = "grabpunish",
    .jumpTableIndex = -1,
    .eventCSSFile = "TM/grabpunishCSS.dat",
    .CSSType = SLCHRKIND_VS,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .playerKind = -1,
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &GrabPunish_MatchData,
};

// Passing Practice CPU Partner (Doubles)
static EventMatchData Passing_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
/* The same 2v1 team select as Grab Punish Practice, sharing its saved teams
 * and characters. */
EventDesc Passing = {
    .tyro_edited = true,
    .eventName = "Passing Practice CPU Partner\n",
    .eventDescription = "Your teammate passes the enemy to you. Hit it\nback and see how long you can keep it up!",
    .eventFile = "passing",
    .jumpTableIndex = -1,
    .eventCSSFile = "TM/grabpunishCSS.dat",
    .CSSType = SLCHRKIND_VS,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .playerKind = -1,
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Passing_MatchData,
};
/* Passing Practice Co-op (Doubles, T11): you and a second human on one team, the enemy
 * CPU on another. Its CSS keeps the humans together (TM/coopCSS.dat), and
 * TwoVsOne_PrepareMatch makes the match the same way, sharing the Doubles
 * events' saved teams. */
EventDesc CoopPassing = {
    .tyro_edited = true,
    .eventName = "Passing Practice Co-op (Beta)\n",
    .eventDescription = "Pass the enemy back and forth with a friend,\nand count your passes and kills together!",
    .eventFile = "cooppassing",
    .jumpTableIndex = -1,
    .eventCSSFile = "TM/coopCSS.dat",
    .CSSType = SLCHRKIND_VS,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .playerKind = -1,
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Passing_MatchData,
};

// Float Cancel Training
static EventMatchData FloatCancel_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = false,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc FloatCancel = {
    .eventName = "Float Cancel Training\n",
    .eventDescription = "Practice Peach's most important\ntechnique!\n",
    .eventFile = "fc",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = CSSID_PEACH, .cpu = -1 },
    .cpuKind = -1,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &FloatCancel_MatchData,
};

static EventMatchData Sweetspot_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc Sweetspot = {
    .tyro_edited = true,
    .eventName = "Side-B Sweetspot\n",
    .eventDescription = "Use a sweetspot Side-B to avoid Marth's\ndown-tilt and grab the ledge!",
    .eventFile = "sweetspot",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_FALCO | CSSID_FOX,
        .cpu = -1,
    },
    .playerKind = -1,
    .cpuKind = CKIND_MARTH,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Sweetspot_MatchData,
};

/* Every character with a recovery up-B: Yoshi's and Jigglypuff's don't recover. */
EventDesc UpBSweetspot = {
    .tyro_edited = true,
    .own_upb_overlay = true, // Its own guides, at its one ledge.
    .eventName = "Up-B Sweetspot\n",
    .eventDescription = "Up-B from the right spot to grab the\nledge, and don't overshoot into Marth!",
    .eventFile = "upbsweetspot",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_DOCTOR_MARIO | CSSID_MARIO | CSSID_LUIGI | CSSID_BOWSER | CSSID_PEACH
            | CSSID_DONKEY_KONG | CSSID_CAPTAIN_FALCON | CSSID_GANONDORF | CSSID_FALCO | CSSID_FOX
            | CSSID_NESS | CSSID_ICE_CLIMBERS | CSSID_KIRBY | CSSID_SAMUS | CSSID_ZELDA | CSSID_LINK
            | CSSID_YOUNG_LINK | CSSID_PICHU | CSSID_PIKACHU | CSSID_MEWTWO | CSSID_GAME_AND_WATCH
            | CSSID_MARTH | CSSID_ROY,
        .cpu = -1,
    },
    .playerKind = -1,
    .cpuKind = CKIND_MARTH,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Sweetspot_MatchData,
};

static EventMatchData LowLaser_MatchData = {
    .timer = MATCH_TIMER_HIDE, .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true, .hideReady = true, .isCreateHUD = true,
    .isCheckForZRetry = true,
};
EventDesc LowLaser = {
    .tyro_edited = true,
    .eventName = "Low Laser Puff Practice\n",
    .eventDescription = "Practice low lasers against a frozen crouching Puff.\nMeasure laser-start and fastfall timing.",
    .eventFile = "lowlaser", .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {.hmn = -1, .cpu = -1},
    .playerKind = -1, .cpuKind = CKIND_JIGGLYPUFF, .stage = -1, /* Stage select; positions use live geometry. */
    .disable_hazards = true, .scoreType = SCORETYPE_KO, .callbackPriority = 16,
    .matchData = &LowLaser_MatchData,
};

/* Escape Samus Up-B and Escape ICs Grab: snapshot escapes against a fixed CPU,
 * with a count-up timer and the percent HUD, like Grab Punish Practice. */
static EventMatchData Escape_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc EscapeSamus = {
    .tyro_edited = true,
    .eventName = "Escape Samus Up-B\n",
    .eventDescription = "Smash DI out of Samus's Screw Attack\nbefore its last hit launches you!",
    .eventFile = "escapesamus",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .playerKind = -1,
    .cpuKind = CKIND_SAMUS,
    .stage = GRKINDEXT_BATTLE,
    .disable_hazards = true,
    .force_sopo = true, // Only one climber to SDI.
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3, // Before the fighters' physics, which runs SDI.
    .matchData = &Escape_MatchData,
};
EventDesc EscapeIC = {
    .tyro_edited = true,
    .eventName = "Escape ICs Grab (Beta)\n",
    .eventDescription = "Mash out of the Ice Climbers' grab as fast as\nyou can, and escape their handoffs!",
    .eventFile = "escapeic",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .playerKind = -1,
    .cpuKind = CKIND_ICECLIMBERS,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = true, // Only you get grabbed: no Nana of yours to free.
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Escape_MatchData,
};

// Laser land training
static EventMatchData LaserLand_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = false,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,

    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc LaserLand = {
    .eventName = "Laser Land Training\n",
    .eventDescription = "Use a laser to board platforms instantly!",
    .eventFile = "laserland",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_FOX | CSSID_FALCO,
        .cpu = -1,
    },
    .playerKind = -1,
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 15,
    .matchData = &LaserLand_MatchData,
};


// Combo Training
EventDesc Combo = {
    .eventName = "Combo Training\n",
    .eventDescription = "L+DPad adjusts percent.\nDPad down moves the CPU.",
    .eventFile = 0,
    .jumpTableIndex = JUMP_COMBO,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

// Attack On Shield Training
EventDesc AttackOnShield = {
    .tyro_muted = true,
    .eventName = "Attack on Shield\n",
    .eventDescription = "Practice attacks on a shielding opponent\nPause to change their OoS option.\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_ATTACKONSHIELD,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc Reversal = {
    .tyro_muted = true,
    .eventName = "Reversal Training\n",
    .eventDescription = "Practice OoS punishes! Pause to choose the\nattack and distance. DPad fine-tunes spacing.",
    .eventFile = 0,
    .jumpTableIndex = JUMP_REVERSAL,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc SDI = {
    .eventName = "SDI Training\n",
    .eventDescription = "Use Smash DI to escape\nFox's up-air!",
    .eventFile = 0,
    .jumpTableIndex = JUMP_SDITRAINING,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_FOX,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

static EventMatchData Powershield_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
/* Falco's lasers or Samus's super missiles (T11), from the training character
 * select, on the stage select's stage. */
EventDesc Powershield = {
    .tyro_edited = true,
    .eventName = "Powershield Training\n",
    .eventDescription = "Powershield Falco's lasers or\nSamus's super missiles!",
    .eventFile = "powershield",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = CSSID_FALCO | CSSID_SAMUS },
    .cpuKind = -1,
    .cpuDefault = CKIND_FALCO,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Powershield_MatchData,
};
/* Falco only (T11): the CPU, Marth unless Change Characters picks another,
 * powershields each laser back, and you powershield it back to it. The CPU is
 * locked on the character select; Final Destination, no stage select. */
EventDesc PowershieldRally = {
    .tyro_edited = true,
    .eventName = "Powershield Powershielded Laser\n",
    .eventDescription = "Shoot a laser: the CPU powershields\nit back. Now powershield it!",
    .eventFile = "psrally",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = CSSID_FALCO, .cpu = CSSID_MARTH },
    .cpuKind = -1,
    .cpuDefault = CKIND_MARTH,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Powershield_MatchData,
};

static EventMatchData EscapeDThrowKnee_MatchData = {
    .timer = MATCH_TIMER_HIDE,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc EscapeDThrowKnee = {
    .eventName = "Escape DThrow Knee\n",
    .eventDescription = "Airdodge out of Falcon's down\nthrow knee kill confirm!",
    .eventFile = "dthrowknee",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_PEACH | CSSID_MARIO | CSSID_DOCTOR_MARIO | CSSID_LUIGI
            | CSSID_MEWTWO | CSSID_ZELDA | CSSID_ICE_CLIMBERS | CSSID_MARTH,
        .cpu = -1
    },
    .cpuKind = CKIND_FALCON,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = true,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &EscapeDThrowKnee_MatchData,
};

EventDesc Ledgetech = {
    .eventName = "Ledgetech Training\n",
    .eventDescription = "Practice ledgeteching\nFalco's down-smash!",
    .eventFile = 0,
    .jumpTableIndex = JUMP_LEDGETECH,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_FALCO,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc AmsahTech = {
    .eventName = "Amsah-Tech Training\n",
    .eventDescription = "Taunt to have Marth Up-B,\nthen ASDI down and tech!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_AMSAHTECH,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_MARTH,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc ShieldDrop = {
    .eventName = "Shield Drop Training\n",
    .eventDescription = "Counter with a shield-drop aerial!\nDPad left/right moves players apart.",
    .eventFile = 0,
    .jumpTableIndex = JUMP_SHIELDDROP,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};
EventDesc WaveshineSDI = {
    .eventName = "Waveshine SDI\n",
    .eventDescription = "Use Smash DI to get out\nof Fox's waveshine!",
    .eventFile = 0,
    .jumpTableIndex = JUMP_WAVESHINESDI,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_DOCTOR_MARIO | CSSID_MARIO | CSSID_BOWSER | CSSID_PEACH | CSSID_YOSHI
                    | CSSID_DONKEY_KONG | CSSID_CAPTAIN_FALCON | CSSID_GANONDORF | CSSID_NESS
                    | CSSID_SAMUS | CSSID_ZELDA | CSSID_LINK,
        .cpu = -1,
    },
    .cpuKind = CKIND_FOX,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc SlideOff = {
    .eventName = "Slide-Off Training\n",
    .eventDescription = "Use Slide-Off DI to slide off\nthe platform and counter attack!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_SLIDEOFF,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_MARTH,
    .stage = GRKINDEXT_PSTAD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc GrabMash = {
    .eventName = "Grab Mash Training\n",
    .eventDescription = "Mash buttons to escape the grab\nas quickly as possible!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_GRABMASH,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_MARTH,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};
EventDesc TechCounter = {
    .eventName = "Ledgetech Marth Counter\n",
    .eventDescription = "Practice ledgeteching\nMarth's counter!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_LEDGETECHCOUNTER,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_FALCO | CSSID_FOX,
        .cpu = -1,
    },
    .cpuKind = CKIND_MARTH,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

static EventMatchData Edgeguard_MatchData = {
    .timer = MATCH_TIMER_COUNTUP,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true,
    .hideReady = true,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 0,
};
EventDesc Edgeguard = {
    .eventName = "Edgeguard Training\n",
    .eventDescription = "Finish off the enemy\nafter you hit them offstage!",
    .eventFile = "edgeguard",
    .jumpTableIndex = -1,
    .tyro_edited = true,
    .own_upb_overlay = true, // Player Up-B Overlay.
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = {
        .hmn = -1,
        .cpu = CSSID_FOX | CSSID_FALCO | CSSID_ZELDA | CSSID_CAPTAIN_FALCON
            | CSSID_MARTH | CSSID_YOSHI | CSSID_PEACH | CSSID_LUIGI | CSSID_DOCTOR_MARIO
            | CSSID_ICE_CLIMBERS | CSSID_JIGGLYPUFF | CSSID_SAMUS
    },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Edgeguard_MatchData,
};

EventDesc EscapeSheik = {
    .eventName = "Escape Sheik Techchase\n",
    .eventDescription = "Practice escaping the tech chase with a\nframe perfect shine or jab SDI!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_ESCAPESHIEK,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_YOSHI |  CSSID_CAPTAIN_FALCON |  CSSID_FALCO |  CSSID_FOX |  CSSID_PIKACHU,
        .cpu = -1,
    },
    .cpuKind = CKIND_SHEIK,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

static EventMatchData Eggs_MatchData = {
    .timer = MATCH_TIMER_COUNTDOWN,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = false,
    .hideReady = false,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 60,
};

EventDesc Eggs = {
    .tyro_edited = true,
    .eventName = "Eggs-ercise \n",
    .eventDescription = "Break the eggs! Only strong hits will\nbreak them. Start = more options.",
    .eventFile = "eggs",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Eggs_MatchData,
};

/* Grabs-ercise (T10): Eggs-ercise's timed minute and Free Practice, with a CPU
 * from the training character select to grab instead of eggs. Its best is in
 * TYEX word 76, not a score slot, so Events_ScoreIndex gives it none. */
EventDesc Grabercise = {
    .tyro_edited = true,
    .own_hop_lines = true, // Jump Lines' Hop Peak Lines.
    .eventName = "Grabs-ercise\n",
    .eventDescription = "Grab the CPU as it walks, runs, dashes\nand rolls around! Start = more options.",
    .eventFile = "grabercise",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_TRAINING,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3, // Before the fighters' input, which reads the CPU's.
    .matchData = &Eggs_MatchData,
};

/* Target Practice (T10): Eggs-ercise's timed minute and Free Practice, with
 * targets for Fox's and Falco's lasers. Its best is in TYEX word 80, not a
 * score slot, so Events_ScoreIndex gives it none. */
EventDesc TargetPractice = {
    .tyro_edited = true,
    .own_hop_lines = true,
    .eventName = "Target Practice\n",
    .eventDescription = "Shoot the targets with your blaster!\nStart = more options.",
    .eventFile = "targets",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_FOX | CSSID_FALCO,
        .cpu = -1,
    },
    .playerKind = -1,
    .cpuKind = -1,
    .stage = -1,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 15, // After the fighters' and lasers' updates.
    .matchData = &Eggs_MatchData,
};

static EventMatchData Slalom_MatchData = {
    .timer = MATCH_TIMER_COUNTDOWN,
    .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = false,
    .hideReady = false,
    .isCreateHUD = true,
    .timerRunOnPause = false,
    .isCheckForZRetry = true,
    .isShowScore = false,
    .isRunStockLogic = false,
    .isDisableHit = false,
    .useKOCounter = false,
    .timerSeconds = 60,
};

EventDesc Slalom = {
    .eventName = "Slalom\n",
    .eventDescription = "Dash-dance around poles\nas quickly as you can!",
    .eventFile = "slalom",
    .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = &Slalom_MatchData,
};

EventDesc Multishine = {
    .eventName = "Shined Blind\n",
    .eventDescription = "How many shines can you\nperform in 10 seconds?",
    .eventFile = 0,
    .jumpTableIndex = JUMP_MULTISHINE,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {
        .hmn = CSSID_FALCO | CSSID_FOX,
        .cpu = -1,
    },
    .cpuKind = -1,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc Reaction = {
    .eventName = "Reaction Test\n",
    .eventDescription = "Test your reaction time by pressing\nany button when you see/hear Fox shine!",
    .eventFile = 0,
    .jumpTableIndex = JUMP_REACTION,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = CKIND_FOX,
    .stage = GRKINDEXT_FD,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

EventDesc Ledgestall = {
    .tyro_edited = true,
    .eventName = "Under Fire - Ledgestall Training\n",
    .eventDescription = "Count perfect ledge refreshes\nwhile the lava rises!\n",
    .eventFile = 0,
    .jumpTableIndex = JUMP_LEDGESTALL,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = { .hmn = -1, .cpu = -1 },
    .cpuKind = -1,
    .stage = GRKINDEXT_ZEBES,
    .disable_hazards = true,
    .force_sopo = false,
    .scoreType = SCORETYPE_KO,
    .callbackPriority = 3,
    .matchData = 0,
};

static EventMatchData LedgegrabSpeedrun_MatchData = {
    .timer = MATCH_TIMER_HIDE, .matchType = MATCH_MATCHTYPE_TIME,
    .hideGo = true, .hideReady = true, .isCreateHUD = true,
    .isCheckForZRetry = true,
};
EventDesc LedgegrabSpeedrun = {
    .tyro_edited = true,
    .eventName = "Ledgegrab Speedrun\n",
    .eventDescription = "How few frames can you reach the ledge\nin? Start = more options.",
    .eventFile = "ledgegrab", .jumpTableIndex = -1,
    .CSSType = SLCHRKIND_EVENT,
    .allowed_characters = {.hmn = -1, .cpu = -1},
    .playerKind = -1, .cpuKind = -1, .stage = -1,
    .disable_hazards = true, .scoreType = SCORETYPE_KO, .callbackPriority = 3,
    .matchData = &LedgegrabSpeedrun_MatchData,
};

///////////////////////
/// Page Defintions ///
///////////////////////

// Minigames
static EventDesc *Minigames_Events[] = {
    &Eggs,
    &Slalom,
    &Multishine,
    &Reaction,
    &Ledgestall,
    &LedgegrabSpeedrun,
    &Grabercise,
    &TargetPractice,
};
static EventPage Minigames_Page = {
    .name = "Minigames",
    .eventNum = countof(Minigames_Events),
    .events = Minigames_Events,
};

// Page 2 Events
static EventDesc *General_Events[] = {
    &Lab,
    &LCancel,
    &Ledgedash,
    &Wavedash,
    &TechChase,
    &Combo,
    &AttackOnShield,
    &Reversal,
    &SDI,
    &Powershield,
    &Ledgetech,
    &AmsahTech,
    &ShieldDrop,
    &WaveshineSDI,
    &SlideOff,
    &GrabMash,
    &LedgeChase,
};
static EventPage General_Page = {
    .name = "General Tech",
    .eventNum = countof(General_Events),
    .events = General_Events,
};

// Page 3 Events
static EventDesc *CharacterSpecific_Events[] = {
    &TechCounter,
    &Edgeguard,
    &Sweetspot,
    &UpBSweetspot,
    &LaserLand,
    &EscapeSheik,
    &EscapeDThrowKnee,
    &FloatCancel,
    &LowLaser,
    &EscapeSamus,
    &EscapeIC,
    &PowershieldRally,
};
static EventPage CharacterSpecific_Page = {
    .name = "Character-specific Tech",
    .eventNum = countof(CharacterSpecific_Events),
    .events = CharacterSpecific_Events,
};

// Page 4 Events: you and a teammate (a CPU, or a second human for Passing
// Practice Co-op) against a CPU enemy, from the VS team select.
static EventDesc *Doubles_Events[] = {
    &GrabPunish,
    &Passing,
    &CoopPassing,
};
static EventPage Doubles_Page = {
    .name = "Doubles",
    .eventNum = countof(Doubles_Events),
    .events = Doubles_Events,
};

// Page 5, shown left of Minigames: every event again, by the name the screen
// shows. Each is the same event as on its own page, with its own score and
// settings. tests/test_all_events.py checks the order and that none is missing.
static EventDesc *AllEvents_Events[] = {
    &AmsahTech,
    &AttackOnShield,
    &Combo,
    &Edgeguard,
    &Eggs,
    &EscapeDThrowKnee,
    &EscapeIC,
    &EscapeSamus,
    &EscapeSheik,
    &FloatCancel,
    &GrabMash,
    &GrabPunish,
    &Grabercise,
    &LCancel,
    &LaserLand,
    &LedgeChase,
    &Ledgedash,
    &LedgegrabSpeedrun,
    &TechCounter,
    &Ledgetech,
    &LowLaser,
    &CoopPassing,
    &Passing,
    &PowershieldRally,
    &Powershield,
    &Reaction,
    &Reversal,
    &SDI,
    &ShieldDrop,
    &Multishine,
    &Sweetspot,
    &Slalom,
    &SlideOff,
    &TargetPractice,
    &TechChase,
    &Lab,
    &Ledgestall,
    &UpBSweetspot,
    &Wavedash,
    &WaveshineSDI,
};
static EventPage AllEvents_Page = {
    .name = "All Events (Alphabetized)",
    .eventNum = countof(AllEvents_Events),
    .events = AllEvents_Events,
};

EventPage *EventPages[] = {
    &Minigames_Page,
    &General_Page,
    &CharacterSpecific_Page,
    &Doubles_Page,
    &AllEvents_Page, // TM_EVENT_PAGE_ALL
};
typedef char event_pages_fit_the_save[(countof(EventPages) == TM_EVENT_PAGE_ALL + 1) ? 1 : -1];
/* Every event once, and a cursor's six bits reach the last. */
typedef char all_events_lists_each_event[(countof(AllEvents_Events) == countof(Minigames_Events) +
    countof(General_Events) + countof(CharacterSpecific_Events) + countof(Doubles_Events) &&
    countof(AllEvents_Events) <= 64) ? 1 : -1];
/* Persisted score identities do not follow menu insertion order. The original
 * 28 events keep slots 0..27, but since T11 only the seven that save a high
 * score own theirs (Events_ScoreIndex); the other slots are free. Slots 28..50
 * hold the versioned preferences extension. Further catalogue changes need a
 * mapping. */
typedef char event_score_map_matches[(countof(Minigames_Events) == 8 &&
    countof(General_Events) == 17 && countof(CharacterSpecific_Events) == 12 &&
    countof(Doubles_Events) == 3) ? 1 : -1];
/* Moves an All Events entry to where it sits on its own page. The caller has
 * checked page and event. */
static void Events_Home(unsigned *page, unsigned *event) {
    if (*page != TM_EVENT_PAGE_ALL) return;
    EventDesc *desc = EventPages[*page]->events[*event];
    for (unsigned p = 0; p < TM_EVENT_PAGE_ALL; ++p)
        for (unsigned e = 0; e < (unsigned)EventPages[p]->eventNum; ++e)
            if (EventPages[p]->events[e] == desc) { *page = p; *event = e; return; }
}
unsigned Events_HomeEvent(unsigned page, unsigned event) {
    if (page < countof(EventPages) && event < (unsigned)EventPages[page]->eventNum) Events_Home(&page, &event);
    return event;
}
unsigned Events_ScoreIndex(unsigned page, unsigned event) {
    if (page >= countof(EventPages) || event >= (unsigned)EventPages[page]->eventNum) return UINT32_MAX;
    /* All Events shares each event's own page's score. */
    Events_Home(&page, &event);
    if (page == TM_EVENT_PAGE_ALL) return UINT32_MAX;
    /* Only the events that save a high score keep a slot, each the one it
     * always had (T11). Eggs-ercise (0), Slalom (1) and Under Fire (4) save
     * theirs in C, and Shined Blind (2) in the legacy event code. Reaction
     * Test (3) never saved one, Ledgegrab Speedrun (5) only keeps session
     * bests, in RAM, and Grabs-ercise (6, T10) and Target Practice (7, T10)
     * keep their bests in the TYEX extension. notes/SCORE-STORAGE-AUDIT.md
     * has what writes each slot. */
    if (page == 0)
        return event < 5 && event != 3 ? event : UINT32_MAX;
    /* Combo Training (5, slot 10), SDI Training (8, slot 13) and Ledgetech
     * Training (10, slot 15) save theirs in the legacy event code; no other
     * General Tech event ever saved one. Ledgechase (16) had slot 50, which is
     * the TYEX extension's since T11, slot 19 (event 14's) holds its
     * global flags since T11 (TM_GLOBALS_OFFSET), and slot 18 (event 13's)
     * its second global word (TM_GLOBALS2_OFFSET). */
    if (page == 1)
        return event == 5 || event == 8 || event == 10 ? 5 + event : UINT32_MAX;
    /* No Character-specific or Doubles event saves a score: slots 21..27 were
     * the first seven Character-specific events'. They and slot 20 hold the
     * event name colors since T11 (TM_EVENT_COLOR_OFFSET). */
    return UINT32_MAX;
}
/* The event name colors' slots (TM_SETTING_EVENT_COLOR): an event's slot is
 * its place in this list, never its place on a page, so a saved color stays
 * with its event however the pages change. Append a new event here; never
 * reorder this list or take an event out of it (leave a removed event's place
 * as 0). The first 39 are the categorized pages' order when the colors were
 * added (T11). tests/test_all_events.py checks that each event is here once. */
static EventDesc *const EventColor_Slots[] = {
    &Eggs, &Slalom, &Multishine, &Reaction, &Ledgestall, &LedgegrabSpeedrun, &Grabercise, &TargetPractice,
    &Lab, &LCancel, &Ledgedash, &Wavedash, &TechChase, &Combo, &AttackOnShield, &Reversal, &SDI,
    &Powershield, &Ledgetech, &AmsahTech, &ShieldDrop, &WaveshineSDI, &SlideOff, &GrabMash, &LedgeChase,
    &TechCounter, &Edgeguard, &Sweetspot, &UpBSweetspot, &LaserLand, &EscapeSheik, &EscapeDThrowKnee,
    &FloatCancel, &LowLaser, &EscapeSamus, &EscapeIC,
    &GrabPunish, &Passing, &CoopPassing,
    &PowershieldRally,
};
typedef char event_colors_have_slots[(countof(EventColor_Slots) >= countof(AllEvents_Events) &&
    countof(EventColor_Slots) <= TM_EVENT_COLOR_SLOTS) ? 1 : -1];
int Events_ColorSlot(unsigned page, unsigned event) {
    if (page >= countof(EventPages) || event >= (unsigned)EventPages[page]->eventNum) return -1;
    EventDesc *desc = EventPages[page]->events[event];
    for (unsigned slot = 0; slot < countof(EventColor_Slots); ++slot)
        if (EventColor_Slots[slot] == desc) return slot;
    return -1;
}
/* What the Event Select Screen draws an event's name in (Display Custom Event
 * Names on ESS.asm), as RGBA: the color saved for it (Z + D-pad left/right, in
 * Custom ESS Button Actions.asm), or else Default, the screen's own colors:
 * muted cyan for a muted legacy event, cyan for an event Tyro changed, gray for
 * another legacy event (no .dat) and 0, the native white, for the rest. */
u32 Events_NameColor(unsigned page, unsigned event) {
    if (page >= countof(EventPages) || event >= (unsigned)EventPages[page]->eventNum) return 0;
    int slot = Events_ColorSlot(page, event);
    unsigned saved = slot < 0 ? TM_EVENT_COLOR_DEFAULT : Settings_Get(TM_SETTING_EVENT_COLOR_SLOT, slot);
    if (saved != TM_EVENT_COLOR_DEFAULT) return OSD_PaletteColor(saved);
    EventDesc *desc = EventPages[page]->events[event];
    if (desc->tyro_muted) return 0x00B4B4FF;
    if (desc->tyro_edited) return 0x00FFFFFF;
    return desc->eventFile ? 0 : 0xB4B4B4FF;
}
/* What the Event Select Screen's description box shows while Z is held
 * (GetEventDescription): the event's name color, by the name the OSD colors
 * use, and how to change it. NULL for an event with no color slot. */
static char *Events_ColorHint(unsigned page, unsigned event) {
    static const char *const names[TM_EVENT_COLOR_COUNT] = { TM_OSD_COLOR_NAMES };
    static char hint[80];
    int slot = Events_ColorSlot(page, event);
    if (slot < 0) return 0;
    unsigned color = Settings_Get(TM_SETTING_EVENT_COLOR_SLOT, slot);
    sprintf(hint, "Name color: %s\nPress left or right to change it.",
            color == TM_EVENT_COLOR_DEFAULT || color >= TM_EVENT_COLOR_COUNT ? "Default" : names[color]);
    return hint;
}

////////////////////////
/// Static Variables ///
////////////////////////

RNGControl rng;

static const TMSettingsAPI settings_api = { Settings_Get, Settings_Set, Settings_Status };
static const TMTrailAPI trails_api = { Trails_Configure, Trails_Clear, Trails_SetOverride };
static unsigned restore_serial;
static unsigned Events_RestoreSerial(void) { return restore_serial; }
void Events_NotifyRestore(void) { restore_serial++; Message_LayoutClear(); }

/* In-event stage and fighter changes. The event's .dat reloads with the new
 * match, so the pending choices and any carried state live here, in the
 * boot-loaded code. */
static int restart_pending, restart_stage = -1;
static PreloadChar restart_fighters[2] = {{-1, 0}, {-1, 0}};
/* A CPU chosen in-event stays as chosen (Zelda is not turned into Sheik) for
 * the rest of that event, including later restarts. */
static int restart_exact_cpu;
static struct { u32 tag, size; u8 data[TM_EVENT_CARRY_SIZE]; } event_carry;
static void Events_Restart(void) {
    restart_pending = 1;
    Memcard_SaveIfChanged();
    stc_match->end_kind = MATCHENDKIND_RETRY;
    stc_match->state = 3;
    Match_EndVS();
}
static void Events_RestartOnStage(int stage) {
    if (!event_vars->event_desc || event_vars->event_desc->stage != -1) return;
    restart_stage = stage;
    Events_Restart();
}
static int Events_RestartOnFighters(int hmn_kind, int hmn_costume, int cpu_kind, int cpu_costume) {
    EventDesc *event = event_vars->event_desc;
    if (!event || event->CSSType == SLCHRKIND_VS || (hmn_kind < 0 && cpu_kind < 0)) return 0;
    if (cpu_kind >= 0 && (event->cpuKind != -1 || event->CSSType != SLCHRKIND_TRAINING)) return 0;
    restart_fighters[0] = (PreloadChar){hmn_kind, hmn_costume};
    restart_fighters[1] = (PreloadChar){cpu_kind, cpu_costume};
    Events_Restart();
    return 1;
}
static void *Events_CarryStore(u32 tag, u32 size) {
    if (!tag || size > sizeof(event_carry.data)) return 0;
    event_carry.tag = tag;
    event_carry.size = size;
    return event_carry.data;
}
static const void *Events_CarryTake(u32 tag, u32 size) {
    if (!tag || event_carry.tag != tag || event_carry.size != size) return 0;
    event_carry.tag = 0;
    return event_carry.data;
}

EventVars stc_event_vars = {
    .event_desc = 0,
    .menu_assets = 0,
    .event_gobj = 0,
    .menu_gobj = 0,
    .rng = &rng,
    .game_timer = 0,
    .flags = 0,
    .Savestate_Save_v1 = Savestate_Save_v1,
    .Savestate_Load_v1 = Savestate_Load_v1,
    .Message_Display = Message_Display,
    .Tip_Display = Tip_Display,
    .Tip_Destroy = Tip_Destroy,
    .GFX_Start = GFX_Start,
    .HUD_DrawRects = HUD_DrawRects,
    .HUD_DrawTris = HUD_DrawTris,
    .HUD_DrawText = HUD_DrawText,
    .HUD_DrawTextEx = HUD_DrawTextEx,
    .HUD_DrawActionLogBar = HUD_DrawActionLogBar,
    .HUD_DrawActionLogKey = HUD_DrawActionLogKey,
    .HUD_DrawInfoPanel = HUD_DrawInfoPanel,
    .settings = &settings_api,
    .trails = &trails_api,
    .clear_action_cues = ActionCues_Clear,
    .set_local_overlay = ActionCues_SetLocalOverlay,
    .get_restore_serial = Events_RestoreSerial,
    .is_protected = ActionCues_IsProtected,
    .set_tangibility_overlay = ActionCues_SetTangibilityOverlay,
    .set_cpu_invincibility_overlay = ActionCues_SetCPUInvincibilityOverlay,
    .set_osd_suppression = OSD_SetEventSuppression,
    .set_powershield_observer = Powershield_SetObserver,
    .set_timing_overlay = ActionCues_SetTimingOverlay,
    .HUD_DrawInfoPanelWithStick = HUD_DrawInfoPanelWithStick,
    .shield_training = ShieldTraining_Control,
    .restart_on_stage = Events_RestartOnStage,
    .carry_store = Events_CarryStore,
    .carry_take = Events_CarryTake,
    .restart_on_fighters = Events_RestartOnFighters,
    .cue_remaining = ActionCues_Remaining,
};

static GOBJ *stc_msgmgr;
static Savestate_v1 *stc_savestate;
static TipMgr stc_tipmgr;

/* Under Fire keeps its native lava/ledge logic, with an event-local C pause
 * menu so its new diagnostic and Exit behave like the other practice events. */
static int under_fire_best, under_fire_count, under_fire_event, under_fire_high_score;
static int under_fire_refresh_pending, under_fire_failed;
static int under_fire_active, under_fire_restart, under_fire_late, under_fire_canvas;
static int under_fire_result_valid;
static Text *under_fire_count_text, *under_fire_inv_text, *under_fire_drop_text;
static int under_fire_drop_valid;
static int under_fire_input_tick, under_fire_input_state;
static int under_fire_in_iasa;
static int under_fire_inv_total, under_fire_inv_frame, under_fire_inv_tick, under_fire_inv_remaining;
static CmSubject *under_fire_camera;
static GOBJ *under_fire_lava_gobj;
enum { UF_HIGHLIGHT, UF_TRAILS, UF_SIDE, UF_PARTICLES, UF_LAVA_OVERLAY, UF_PILLARS, UF_REFRESH_OSDS, UF_SUPPRESS_OSDS, UF_EXIT };
static void UnderFire_ChangeSide(GOBJ *menu, int value) { under_fire_restart = 1; }
static void UnderFire_ChangeParticles(GOBJ *menu, int value) {
    Settings_Set(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_ATTACK_PARTICLES, value);
    // Do not destroy all owned effects: that also erases the ledge-grab cue
    // and double-jump rings. New attack effects are filtered at their spawn.
}
static void UnderFire_ChangeLavaOverlay(GOBJ *menu, int value);
static void UnderFire_SyncLava(GOBJ *gobj);
static void UnderFire_ChangePillars(GOBJ *menu, int value);
static void UnderFire_UpdateCounterText(void) {
    if (!under_fire_count_text) return;
    for (int row = 10; row < 15; ++row)
        Text_SetText(under_fire_count_text, row, "High Score: %d", under_fire_high_score);
    for (int row = 0; row < 5; ++row)
        Text_SetText(under_fire_count_text, row, "Perfect Refreshes: %d", under_fire_count);
    for (int row = 5; row < 10; ++row)
        Text_SetText(under_fire_count_text, row, "Session Best: %d", under_fire_best);
}
void UnderFire_UpdateScore(int perfect_refresh) {
    if (!under_fire_active || under_fire_failed || perfect_refresh != 1) return;
    if (under_fire_count < 2147483647) ++under_fire_count;
    if (under_fire_count > under_fire_best) under_fire_best = under_fire_count;
    UnderFire_UpdateCounterText();
}
static void UnderFire_Exit(GOBJ *menu) {
    if (!under_fire_active) return;
    under_fire_active = 0;
    ActionCues_SetTangibilityOverlay(0);
    Trails_SetOverride(0);
    OSD_SetEventSuppression(0);
    UnderFire_SyncLava(under_fire_lava_gobj); // Inactive now: shows the lava again.
    int counter_record = Settings_Get(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_COUNTER_SCORE);
    if (under_fire_best > 0 && (!counter_record || under_fire_best > Events_GetSavedScore(under_fire_event))) {
        Settings_Set(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_COUNTER_SCORE, 1);
        Events_StoreEventScore(under_fire_event, under_fire_best);
        Events_SetEventAsPlayed(under_fire_event);
    }
    if (menu && menu->userdata && ((MenuData *)menu->userdata)->mode == MenuMode_Paused)
        EventMenu_ExitMenu(menu);
    Memcard_SaveIfChanged();
    stc_match->state = 3;
    Match_EndVS();
}
static const char *under_fire_trail_names[] = { TM_TRAIL_OVERRIDE_LABELS };
static const char *under_fire_side_names[] = {"Left", "Right"};
static EventOption under_fire_options[] = {
    {.kind = OPTKIND_TOGGLE, .val = 1, .name = "Highlight Dropped Invincibility",
     .desc = {"Pulse red whenever invincibility/intangibility drops.",
              "Overrides the Invincibility Overlay while On."}},
    {.kind = OPTKIND_STRING, .name = "Hitbox Trails", .values = under_fire_trail_names,
     .value_num = TM_TRAIL_OVERRIDE_COUNT,
     .desc = {"Choose this event's trails, including Off.", "Overrides global hitbox trails during this event."}},
    {.kind = OPTKIND_STRING, .name = "Ledge Side", .values = under_fire_side_names,
     .value_num = 2, .OnChange = UnderFire_ChangeSide,
     .desc = {"Choose the left or right ledge.", "D-pad Left/Right also switches and restarts."}},
    {.kind = OPTKIND_TOGGLE, .name = "Disable Attack Particles", .OnChange = UnderFire_ChangeParticles,
     .desc = {"Hide attack effects, including Fox/Falco up-B.", "Keep ledge-grab circles and double-jump rings.", "This setting is saved."}},
    {.kind = OPTKIND_TOGGLE, .name = "Lava Overlay", .OnChange = UnderFire_ChangeLavaOverlay,
     .desc = {"Draw the lava as a see-through overlay on top,",
              "so ledge grabs stay visible once it rises.",
              "The lava still hurts at the same height.", "This setting is saved."}},
    {.kind = OPTKIND_TOGGLE, .name = "Remove Fleshy Pillars", .OnChange = UnderFire_ChangePillars,
     .desc = {"Make the pillars under the side platforms",
              "invisible and intangible. Attacks pass through.",
              "The platforms stay where they are.", "This setting is saved."}},
    {.kind = OPTKIND_TOGGLE, .val = 1, .name = "Ledge Refresh OSTs",
     .desc = {"Show Ledge Drop and Invincibility together.",
              "Perfect stall: 29f protection / 29f lockout.",
              "Regrab at expiry renews it: green 0 = perfect.",
              "1-2f late is magenta; later failures are red."}},
    {.kind = OPTKIND_TOGGLE, .val = 1, .name = "Suppress Global OSTs",
     .desc = {"Hide global OSDs during this event only.", "Your saved global choices stay unchanged.",
              "Ledge Refresh OSTs and the counter stay visible."}},
    {.kind = OPTKIND_FUNC, .name = "Exit", .OnSelect = UnderFire_Exit,
     .desc = {"Return to the Event Selection Screen."}},
};
/* Lava Overlay: once Brinstar's lava (map GObj 8) rises it draws over the
 * ledge and hides the hand grab. While On, hide the lava's model and draw a
 * translucent stand-in at the same height over everything, stage and fighters
 * included: the fighter and the ledge grab stay visible through it. The lava's hitbox and rise are untouched, and only
 * per-match joint flags change, never the stage file's shared data. */
#define UF_LAVA_MAP_GOBJ 8
#define UF_LAVA_SURFACE_OFFSET 55 /* The ASM places the joint 55 above the surface. */
#define UF_LAVA_JOINTS 64
#define UF_LAVA_HALF_WIDTH 400
#define UF_LAVA_DEPTH 400
static JOBJ *under_fire_lava_hidden[UF_LAVA_JOINTS];
static int under_fire_lava_hidden_num;
static int UnderFire_LavaOn(void) {
    return under_fire_active && under_fire_options[UF_LAVA_OVERLAY].val;
}
static GOBJ *UnderFire_MapGObj(int index) {
    if (Stage_ExternalToInternal(Stage_GetExternalID()) != GRKIND_ZEBES) return 0;
    GOBJ *map = Stage_GetMapGObj(index);
    MapData *data = map ? map->userdata : 0;
    return data && data->index == index ? map : 0;
}
static JOBJ *UnderFire_LavaRoot(void) {
    GOBJ *map = UnderFire_MapGObj(UF_LAVA_MAP_GOBJ);
    return map ? map->hsd_object : 0;
}
// Remember only the joints this overlay hid, so Off restores the model exactly.
static void UnderFire_HideLava(JOBJ *joint) {
    for (; joint; joint = joint->sibling) {
        if (!(joint->flags & JOBJ_HIDDEN) && under_fire_lava_hidden_num < UF_LAVA_JOINTS) {
            JOBJ_SetFlags(joint, JOBJ_HIDDEN);
            under_fire_lava_hidden[under_fire_lava_hidden_num++] = joint;
        }
        UnderFire_HideLava(joint->child);
    }
}
static void UnderFire_SyncLava(GOBJ *gobj) {
    // Without the overlay GOBJ nothing would stand in, so keep the lava shown.
    if (!UnderFire_LavaOn() || !under_fire_lava_gobj) {
        while (under_fire_lava_hidden_num)
            JOBJ_ClearFlags(under_fire_lava_hidden[--under_fire_lava_hidden_num], JOBJ_HIDDEN);
        return;
    }
    JOBJ *root = under_fire_lava_hidden_num ? 0 : UnderFire_LavaRoot();
    if (root) UnderFire_HideLava(root);
}
// GFX_Start with depth testing off, through HSD's cached state so later draws
// restore their own modes normally.
static void UnderFire_LavaBegin(u16 count, u8 shape, u8 size) {
    Mtx mtx;
    HSD_ClearVtxDesc();
    GXSetCurrentMtx(0);
    COBJ_GetViewingMtx(COBJ_GetCurrent(), &mtx);
    GXLoadPosMtxImm(mtx, 0);
    HSD_StateSetLineWidth(size, 5);
    HSD_SetupRenderMode(0x68000002);
    HSD_StateSetZMode(GX_DISABLE, GX_ALWAYS, GX_DISABLE);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    HSD_StateSetCullMode(0);
    GXBegin(shape, GX_VTXFMT0, count);
}
static void UnderFire_LavaGX(GOBJ *gobj, int pass) {
    if (pass != 2 || !UnderFire_LavaOn()) return;
    // Read the joint the ASM moves (Stage_map_gobj_LoadJObj index 0); the
    // tree's root stays put, so its height never rises.
    JOBJ *root = UnderFire_LavaRoot();
    JOBJ *moved = root ? Stage_GetMapGObjJObj(Stage_GetMapGObj(UF_LAVA_MAP_GOBJ), 0) : 0;
    if (!moved) return;
    float top = moved->trans.Y - UF_LAVA_SURFACE_OFFSET, bottom = top - UF_LAVA_DEPTH;
    // Premultiplied, as GFX_AddVtx expects.
    static const GXColor fill = {110, 36, 0, 110}, surface = {255, 150, 40, 255};
    UnderFire_LavaBegin(4, GX_TRIANGLEFAN, 0);
    GFX_AddVtx(-UF_LAVA_HALF_WIDTH, top, 0, fill);
    GFX_AddVtx(UF_LAVA_HALF_WIDTH, top, 0, fill);
    GFX_AddVtx(UF_LAVA_HALF_WIDTH, bottom, 0, fill);
    GFX_AddVtx(-UF_LAVA_HALF_WIDTH, bottom, 0, fill);
    UnderFire_LavaBegin(2, GX_LINES, 12);
    GFX_AddVtx(-UF_LAVA_HALF_WIDTH, top, 0, surface);
    GFX_AddVtx(UF_LAVA_HALF_WIDTH, top, 0, surface);
}
/* Remove Fleshy Pillars: each pillar is only a map item's hurtbox and a skinned
 * model, with no collision lines. An intangible hurtbox ends every hit, and a
 * pillar that can't be hit never breaks, so its side platform stays down. The
 * meshes hide with their own flag, which the display checks for each DObj
 * (80374418) and no joint animation touches. The joint flags are kept for a
 * pillar that's breaking or regrowing, and set every frame on link 5, after the
 * stage's animation (1) and think (4). Only per-match instances change, so Exit
 * has nothing to restore. */
typedef struct {
    u8 state; // 0 idle, 1 breaking, 2 broken, 3 growing back.
    u8 pad[27];
    GOBJ *item; // Holds the hurtbox.
} UnderFirePillar;
#define UF_PILLARS_LINK 5
/* Left, then right: the map GObj, its pillar mesh, and its pillar's MapData
 * offset. The mesh's child is the rest of the column. Stage_GetMapGObjJObj counts
 * from the file's root as 0: the game puts a scale joint above it (801C1768), and
 * the joints before these are the skeleton's bones, which hold no meshes. */
static const struct { u8 map_gobj, mesh_joint, offset; } under_fire_pillars[] = {
    {6, 37, 200},
    {7, 19, 196},
};
static void UnderFire_HideMeshes(JOBJ *joint, int hidden) {
    for (DOBJ *mesh = joint ? joint->dobj : 0; mesh; mesh = mesh->next)
        mesh->flags = hidden ? mesh->flags | DOBJ_HIDDEN : mesh->flags & ~DOBJ_HIDDEN;
}
static void UnderFire_SetPillars(int removed) {
    for (unsigned i = 0; i < countof(under_fire_pillars); ++i) {
        GOBJ *map = UnderFire_MapGObj(under_fire_pillars[i].map_gobj);
        JOBJ *mesh = map ? Stage_GetMapGObjJObj(map, under_fire_pillars[i].mesh_joint) : 0;
        if (!mesh) continue;
        UnderFirePillar *pillar = (void *)((char *)map->userdata + under_fire_pillars[i].offset);
        Item_SetHurtboxTangibility(pillar->item, removed ? 2 : 0); // Spawn sets 0.
        UnderFire_HideMeshes(mesh, removed);
        UnderFire_HideMeshes(mesh->child, removed);
        if (removed) {
            JOBJ_SetFlags(mesh, JOBJ_HIDDEN);
            JOBJ_SetFlags(mesh->child, JOBJ_HIDDEN);
            continue;
        }
        JOBJ_ClearFlags(mesh, JOBJ_HIDDEN);
        // Break and regrow animate this flag, and regrowing shows it again.
        if (pillar->state == 0) JOBJ_ClearFlags(mesh->child, JOBJ_HIDDEN);
    }
}
static void UnderFire_SyncPillars(GOBJ *gobj) {
    if (under_fire_options[UF_PILLARS].val) UnderFire_SetPillars(1);
}
static void UnderFire_ChangePillars(GOBJ *menu, int value) {
    Settings_Set(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_REMOVE_PILLARS, value);
    UnderFire_SetPillars(value); // Apply now: a toggle while paused runs no procs.
}
static void UnderFire_InitLava(void) {
    under_fire_lava_hidden_num = 0;
    under_fire_lava_gobj = GObj_Create(0, 7, 0);
    if (!under_fire_lava_gobj) return;
    GObj_AddProc(under_fire_lava_gobj, UnderFire_SyncLava, 0);
    GObj_AddProc(under_fire_lava_gobj, UnderFire_SyncPillars, UF_PILLARS_LINK);
    // The in-game effects link draws after the stage and fighters.
    GObj_AddGXLink(under_fire_lava_gobj, UnderFire_LavaGX, MATCHGX_EFFECT, 255);
    UnderFire_SyncLava(under_fire_lava_gobj);
    UnderFire_SyncPillars(under_fire_lava_gobj);
}
static void UnderFire_ChangeLavaOverlay(GOBJ *menu, int value) {
    Settings_Set(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_LAVA_OVERLAY, value);
    UnderFire_SyncLava(under_fire_lava_gobj); // Apply now: a toggle while paused runs no procs.
}
static EventMenu under_fire_menu = {
    .on_exit = UnderFire_Exit,
    .name = "Under Fire - Ledgestall Training", .option_num = countof(under_fire_options),
    .options = under_fire_options,
};
static void UnderFire_UpdateCamera(void) {
    if (!under_fire_camera) return;
    Vec3 ledge;
    // Brinstar's two native ledge floors, shared with the ASM ledge table.
    int right = under_fire_options[UF_SIDE].val;
    if (right) Stage_GetRightOfLineCoordinates(17, &ledge);
    else Stage_GetLeftOfLineCoordinates(5, &ledge);
    under_fire_camera->cam_pos = ledge;
    under_fire_camera->cam_pos.X += right ? -35 : 35;
    under_fire_camera->cam_pos.Y += 20;
}
void UnderFire_SetCamera(CmSubject *camera) {
    under_fire_camera = camera;
    UnderFire_UpdateCamera();
}
// Called by the native practice callback, or immediately before
// placing the player on a ledge. Bit 1 requests the existing complete restore.
int UnderFire_Control(GOBJ *fighter, int reset, int effect_id) {
    // Effect_SpawnSync supplies the owner for models AND loose particles.
    // This pure query is called before spawning, including late accessory GFX.
    if (reset == 2) {
        if (!under_fire_active || !under_fire_options[UF_PARTICLES].val ||
            !fighter || fighter->entity_class != 4 || !fighter->userdata) return 0;
        FighterData *ft = fighter->userdata;
        if (ft->ply != 0 || effect_id == 1052) return 0; // Native ledge-grab circle.
        return ft->state_kind == FTSTATEKIND_ATTACK || ft->state_kind == FTSTATEKIND_SPECIAL ||
            (ft->state_id >= ASID_CLIFFATTACKSLOW && ft->state_id <= ASID_CLIFFATTACKQUICK);
    }
    int side = under_fire_options[UF_SIDE].val;
    if (reset) {
        under_fire_restart = under_fire_late = 0;
        under_fire_count = under_fire_refresh_pending = under_fire_failed = 0;
        UnderFire_UpdateCounterText();
        under_fire_result_valid = 0;
        under_fire_drop_valid = 0;
        under_fire_input_tick = under_fire_input_state = -1;
        under_fire_in_iasa = 0;
        under_fire_inv_total = under_fire_inv_frame = under_fire_inv_remaining = 0;
        under_fire_inv_tick = -1;
        if (under_fire_inv_text) under_fire_inv_text->hidden = 1;
        if (under_fire_drop_text) under_fire_drop_text->hidden = 1;
        UnderFire_UpdateCamera();
        return side;
    }
    if (!under_fire_active || Pause_CheckStatus(1) == 2) return side;
    FighterData *ft = fighter->userdata;
    if (ft->flags.dead || ft->flags.hitstun ||
        (ft->state_id >= ASID_DAMAGEHI1 && ft->state_id <= ASID_DAMAGEFLYROLL)) under_fire_failed = 1;
    int down = ft->input.down;
    if (down & (HSD_BUTTON_DPAD_LEFT | HSD_BUTTON_DPAD_RIGHT)) {
        side = !(down & HSD_BUTTON_DPAD_LEFT);
        under_fire_options[UF_SIDE].val = under_fire_options[UF_SIDE].val_prev = side;
        under_fire_restart = 1;
    }
    if (!ft->flags.freeze && !ft->flags.hitlag && ft->dmg.hitlag_frames <= 0) {
        if (ft->hurt.intang_frames.ledge > 0) under_fire_late = 0;
        else if (under_fire_late < 32767) ++under_fire_late;
    }
    return side | (under_fire_restart ? 2 : 0);
}
static void UnderFire_ShowDrop(int frame) {
    if (!under_fire_options[UF_REFRESH_OSDS].val) return;
    if (!under_fire_drop_text) {
        Text *text = Text_CreateText(2, under_fire_canvas);
        if (!text) return;
        under_fire_drop_text = text;
        text->kerning = 1;
        text->align = 1;
        text->trans.X = 255;
        text->trans.Y = 100;
        text->viewport_scale.X = text->viewport_scale.Y = 1;
        text->scale.X = text->scale.Y = 0.45f;
        Text_AddSubtext(text, 0, 0, "");
        Text_AddSubtext(text, 0, 22, "");
    }
    Text *text = under_fire_drop_text;
    Text_SetText(text, 0, "Ledge Drop");
    u32 color = OSD_PaletteColor(frame == 1 ? TM_COLOR_GREEN :
        frame == 2 || frame == 3 ? TM_COLOR_MAGENTA : TM_COLOR_RED);
    Text_SetText(text, 1, "%df", frame);
    Text_SetColor(text, 1, (GXColor *)&color);
    text->hidden = 0;
    under_fire_drop_valid = 1;
}

#if 0
/* Retired Act diagnostic, retained for posterity. It used the same
 * invincibility-cycle origin as Ledge Drop. The second drop/fastfall count
 * has been removed; this display and its menu option are intentionally off. */
static void UnderFire_ShowAct(int frame) {
    static Text *text;
    if (!text) {
        text = Text_CreateText(2, under_fire_canvas);
        if (!text) return;
        text->kerning = text->align = 1;
        text->trans = (Vec3){320,100,0};
        text->viewport_scale.X = text->viewport_scale.Y = 1;
        text->scale.X = text->scale.Y = .45f;
        Text_AddSubtext(text,0,0,"Act");
        Text_AddSubtext(text,0,22,"");
    }
    GXColor white = {255,255,255,255};
    Text_SetText(text,1,"%df",frame);
    Text_SetColor(text,1,&white);
    text->hidden = 0;
}
static int UnderFire_IsFall(int state) { return state >= ASID_FALL && state <= ASID_FALLAERIALB; }
static int UnderFire_IsAirAction(int next) {
    return next == ASID_JUMPAERIALF || next == ASID_JUMPAERIALB || next == ASID_ESCAPEAIR ||
        (next >= ASID_ATTACKAIRN && next <= ASID_ATTACKAIRLW) ||
        (next >= ASID_LIGHTTHROWAIRF && next <= ASID_LIGHTTHROWAIRLW) ||
        (next >= ASID_LIGHTTHROWAIRF4 && next <= ASID_LIGHTTHROWAIRLW4) || next >= 341;
}
#endif
static void UnderFire_CaptureInvincibility(FighterData *ft) {
    int tick = stc_match->time_frames;
    if (under_fire_inv_tick == tick) return;
    under_fire_inv_tick = tick;
    under_fire_inv_remaining = ft->hurt.intang_frames.ledge;
    if (under_fire_inv_total > 0) {
        if (under_fire_inv_remaining > 0) {
            // CliffWait first requires a neutral stick-release latch. The
            // grant frame cannot drop; the next (first legal) frame is 1.
            under_fire_inv_frame = under_fire_inv_total - under_fire_inv_remaining;
        } else if (under_fire_inv_frame < 32767) ++under_fire_inv_frame;
    }
}
// phase: 0/1 bracket IASA; 2 samples a state change; 3 observes a native
// protection grant; 4 samples every animation update, even with no IASA.
void UnderFire_Timing(FighterData *ft, int phase, int next) {
    if (!under_fire_active || ft->ply != 0 || ft->flags.ms) return;
    if (phase == 1) { under_fire_in_iasa = 0; return; }
    if (phase == 3) {
        if (ft->state_id == ASID_CLIFFWAIT && next > 0) {
            under_fire_inv_total = next > ft->hurt.intang_frames.ledge ? next : ft->hurt.intang_frames.ledge;
            under_fire_inv_frame = under_fire_inv_remaining = 0;
            under_fire_inv_tick = -1;
        }
        return;
    }
    if (ft->flags.dead || ft->flags.sleep || ft->flags.freeze || ft->flags.hitlag || ft->dmg.hitlag_frames > 0) return;
    int state = ft->state_id;
    if (phase == 4) { UnderFire_CaptureInvincibility(ft); return; }
    if (phase == 0) {
        UnderFire_CaptureInvincibility(ft);
        int tick = stc_match->time_frames;
        under_fire_in_iasa = 1;
        if (under_fire_input_tick == tick) return;
        under_fire_input_tick = tick;
        under_fire_input_state = state;
        return;
    }
    int from_input = under_fire_in_iasa && under_fire_input_tick == stc_match->time_frames && under_fire_input_state == state;
    // The SDK exposes state variables as integers; read the native float
    // without aliasing that storage through a different struct type.
    float cliff_fall_timer;
    memcpy(&cliff_fall_timer, &ft->state_var.state_var2, sizeof(cliff_fall_timer));
    if (from_input && state == ASID_CLIFFWAIT && next == ASID_FALL &&
        cliff_fall_timer > 0)
        UnderFire_ShowDrop(under_fire_inv_frame);
    if (state == ASID_CLIFFWAIT && next != state && under_fire_inv_total > 0)
        under_fire_refresh_pending = 1;
#if 0 // Retired Act OSD: display only the invincibility-cycle frame.
    if (from_input && UnderFire_IsFall(state) && !UnderFire_IsFall(next) && UnderFire_IsAirAction(next)) {
        UnderFire_ShowAct(under_fire_inv_frame);
    }
#endif
}
void UnderFire_Regrab(GOBJ *fighter) {
    if (!under_fire_active) return;
    FighterData *ft = fighter->userdata;
    if (ft->ply != 0 || ft->flags.ms) return;
    // Keep this frame's pre-transition sample: catch/state cleanup can already
    // have cleared the live timer. Do not confuse that with expired protection.
    int remaining = ft->hurt.intang_frames.ledge;
    if (under_fire_inv_tick == stc_match->time_frames && under_fire_inv_remaining > remaining)
        remaining = under_fire_inv_remaining;
    int late = under_fire_inv_total > 0 && under_fire_inv_frame >= under_fire_inv_total
        ? under_fire_inv_frame - under_fire_inv_total + 1 : under_fire_late > 0 ? under_fire_late : 1;
    /* Because the remaining intangibility and the ledgegrab lockout are both
     * exactly 29 frames, a perfectly executed stall regrabs the ledge on the
     * exact frame your invincibility ends, offering 100% total intangibility.
     * https://smashboards.com/threads/question-about-firefox-ledgestall.357655/
     * That refresh boundary is green 0; additional tangible frames are -1,
     * -2, etc. Earlier catches retain +frames. This is a diagnostic convention,
     * not a change to the engine's protection or ledge-grab eligibility. */
    int result = remaining > 0 ? remaining : 1 - late;
    // Score once per completed ledge departure/catch, independently of OSDs.
    // Initial placement, duplicate callbacks and failed refreshes never count.
    if (under_fire_refresh_pending && under_fire_inv_total > 0 && !ft->flags.dead && !ft->flags.hitstun)
        UnderFire_UpdateScore(result == 0);
    under_fire_refresh_pending = 0;
    if (!under_fire_options[UF_REFRESH_OSDS].val) return;
    if (!under_fire_inv_text) {
        Text *text = Text_CreateText(2, under_fire_canvas);
        if (!text) return;
        under_fire_inv_text = text;
        text->kerning = 1;
        text->align = 1;
        text->trans.X = 385;
        text->trans.Y = 100;
        text->viewport_scale.X = text->viewport_scale.Y = 1;
        text->scale.X = text->scale.Y = 0.45f;
        Text_AddSubtext(text, 0, 0, "Invincibility");
        Text_AddSubtext(text, 0, 22, "");
    }
    u32 color = OSD_PaletteColor(result >= 0 ? TM_COLOR_GREEN :
        result >= -2 ? TM_COLOR_MAGENTA : TM_COLOR_RED);
    Text_SetText(under_fire_inv_text, 1, result ? "%+df" : "%df", result);
    Text_SetColor(under_fire_inv_text, 1, (GXColor *)&color);
    under_fire_inv_text->hidden = 0;
    under_fire_result_valid = 1;
}
static void UnderFire_Update(void) {
    if (!under_fire_active) return;
    /* The native practice restore resets match time. The menu must also allow
     * closing while paused, which EventMenu_Update handles independently. */
    stc_event_vars.game_timer = stc_match->time_frames;
    EventMenu_Update(stc_event_vars.menu_gobj);
    if (!under_fire_active) return;
    // Hide both native timer models, including after unpause restores the HUD.
    Match_HideTimer();
    if (under_fire_count_text)
        under_fire_count_text->hidden = ((MenuData *)stc_event_vars.menu_gobj->userdata)->mode == MenuMode_Paused;
    if (under_fire_inv_text)
        under_fire_inv_text->hidden = !under_fire_result_valid || !under_fire_options[UF_REFRESH_OSDS].val ||
            ((MenuData *)stc_event_vars.menu_gobj->userdata)->mode == MenuMode_Paused;
    if (under_fire_drop_text)
        under_fire_drop_text->hidden = !under_fire_drop_valid || !under_fire_options[UF_REFRESH_OSDS].val ||
            ((MenuData *)stc_event_vars.menu_gobj->userdata)->mode == MenuMode_Paused;
    if (((MenuData *)stc_event_vars.menu_gobj->userdata)->mode != MenuMode_Paused)
        Develop_UpdateMatchHotkeys();
}
void UnderFire_InitMenu(void) {
    under_fire_best = under_fire_count = under_fire_refresh_pending = under_fire_failed = 0;
    under_fire_active = 1;
    under_fire_restart = under_fire_late = 0;
    under_fire_result_valid = 0;
    under_fire_camera = 0;
    under_fire_inv_text = 0;
    under_fire_drop_text = 0;
    under_fire_drop_valid = 0;
    under_fire_input_tick = under_fire_input_state = -1;
    under_fire_in_iasa = 0;
    under_fire_inv_total = under_fire_inv_frame = under_fire_inv_remaining = 0;
    under_fire_inv_tick = -1;
    under_fire_event = stc_memcard->EventBackup.event;
    under_fire_count_text = 0;
    for (int row = 0; row < UF_EXIT; ++row) {
        int value = row == UF_HIGHLIGHT || row == UF_REFRESH_OSDS || row == UF_SUPPRESS_OSDS;
        under_fire_options[row].val = under_fire_options[row].val_prev = value;
    }
    under_fire_menu.scroll = under_fire_menu.cursor = 0;
    stc_event_vars.event_desc = &Ledgestall;
    stc_event_vars.menu_gobj = EventMenu_Init(&under_fire_menu);
    under_fire_options[UF_PARTICLES].val = under_fire_options[UF_PARTICLES].val_prev =
        Settings_Get(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_ATTACK_PARTICLES);
    under_fire_options[UF_LAVA_OVERLAY].val = under_fire_options[UF_LAVA_OVERLAY].val_prev =
        Settings_Get(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_LAVA_OVERLAY);
    under_fire_options[UF_PILLARS].val = under_fire_options[UF_PILLARS].val_prev =
        Settings_Get(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_REMOVE_PILLARS);
    // The pre-counter format stores survival time, not a refresh count.
    under_fire_high_score = Settings_Get(TM_SETTING_UNDERFIRE, TM_UNDERFIRE_COUNTER_SCORE) ?
        Events_GetSavedScore(under_fire_event) : 0;
    if (under_fire_high_score < 0) under_fire_high_score = 0;
    Trails_SetOverride(&under_fire_options[1].val);
    ActionCues_SetTangibilityOverlay(&under_fire_options[0].val);
    OSD_SetEventSuppression(&under_fire_options[UF_SUPPRESS_OSDS].val);
    UnderFire_InitLava();
    stc_hsd_update->onFrame = UnderFire_Update;
    int canvas = Text_CreateCanvas(2, 0, 0, 0, 0, GXLINK_HUD, 81, 19);
    under_fire_canvas = canvas;
    Text *text = Text_CreateText(2, canvas);
    if (!text) return;
    under_fire_count_text = text;
    text->kerning = 1;
    text->align = 1;
    text->trans.X = 320;
    text->trans.Y = 55;
    text->viewport_scale.X = text->viewport_scale.Y = 1;
    text->scale.X = text->scale.Y = 0.8f;
    GXColor shadow = {0, 0, 0, 255};
    static const Vec2 offsets[4] = {{-1,-1}, {1,-1}, {-1,1}, {1,1}};
    for (int row = 0; row < 4; ++row) {
        int subtext = Text_AddSubtext(text, offsets[row].X, offsets[row].Y, "");
        Text_SetColor(text, subtext, &shadow);
    }
    int foreground = Text_AddSubtext(text, 0, 0, "");
    GXColor gold = {255, 225, 65, 255};
    Text_SetColor(text, foreground, &gold);
    // Smaller saved record above, session best below the large current count.
    // All three share pause visibility and the outlined gold style.
    for (int group = 0; group < 2; ++group) {
        for (int row = 0; row < 5; ++row) {
            float x = row < 4 ? offsets[row].X : 0;
            float y = (group ? -28 : 34) + (row < 4 ? offsets[row].Y : 0);
            int subtext = Text_AddSubtext(text, x, y, "");
            Text_SetColor(text, subtext, row < 4 ? &shadow : &gold);
            Text_SetScale(text, subtext, 0.5625f, 0.5625f); // .8 * .5625 = original .45 scale.
        }
    }
    UnderFire_UpdateCounterText();
}

static Vec2 stc_msg_queue_offsets_vertical[] = {
    {0, 5.15f},
    {0, 5.15f},
    {0, 5.15f},
    {0, 5.15f},
    {0, 5.15f},
    {0, 5.15f},
    {0, -5.15f}
};
static Vec3 stc_msg_queue_pos_sides[] = {
    {-22.f, -13.f, 0},
    {-7.f, -13.f, 0},
    {7.f, -13.f, 0},
    {22.f, -13.f, 0},
    {0, 0, 0},
    {0, 0, 0},
    {0, -5.15f, 0}
};

static Vec2 stc_msg_queue_offsets_horizontal[] = {
    {12.5f, 0},
    {12.5f, 0},
    {12.5f, 0},
    {12.5f, 0},
    {12.5f, 0},
    {12.5f, 0},
    {-12.5f, 0},
};
static Vec3 stc_msg_queue_pos_top[] = {
    {-22.f, 20.f, 0},
    {-22.f, 14.f, 0},
    {-22.f, 8.f, 0},
    {-22.f, 2.f, 0},
    {0, 0, 0},
    {0, 0, 0},
    {22.f, 20.f, 0}
};
static GXColor stc_msg_colors[] = {
    {255, 255, 255, 255},
    {141, 255, 110, 255},
    {255, 162, 186, 255},
    {255, 240, 0, 255},
};

//////////////////
/// Primitives ///
//////////////////

void GFX_Start(u16 vtx_count, GFX_Params params)
{
    // mostly copy pasted from 80391A04
    Mtx mtx;
    HSD_ClearVtxDesc();
    GXSetCurrentMtx(0);
    COBJ_GetViewingMtx(COBJ_GetCurrent(), &mtx);
    GXLoadPosMtxImm(mtx, 0);
    HSD_StateSetLineWidth(params.size, 5);
    HSD_StateSetPointSize(params.size, 5);
    HSD_SetupRenderMode(0x68000002);
    // Through HSD's cached state, so later draws restore their own modes.
    if (params.no_depth)
        HSD_StateSetZMode(GX_DISABLE, GX_ALWAYS, GX_DISABLE);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    HSD_StateSetCullMode(0);
    COBJ_GetViewingMtx(COBJ_GetCurrent(), &mtx);

    GXBegin(params.shape, GX_VTXFMT0, vtx_count);
}

static void DrawStickDiagram(float cx, float cy, float rx, float ry, Vec2 direction)
{
    static const Vec2 gate[8] = {
        {1, 0}, {.70710678f, .70710678f}, {0, 1}, {-.70710678f, .70710678f},
        {-1, 0}, {-.70710678f, -.70710678f}, {0, -1}, {.70710678f, -.70710678f},
    };
    if (rx <= 0 || ry <= 0) return;
    GXColor outline = {180, 190, 205, 255}, stick = {255, 255, 255, 255};
    GFX_Start(16, (GFX_Params){.shape = GX_LINES, .size = 6});
    for (unsigned i = 0; i < countof(gate); ++i) {
        Vec2 a = gate[i], b = gate[(i + 1) % countof(gate)];
        GFX_AddVtx(cx + a.X * rx, cy + a.Y * ry, 0, outline);
        GFX_AddVtx(cx + b.X * rx, cy + b.Y * ry, 0, outline);
    }
    float tx, ty;
    OSD_StickTip(direction.X, direction.Y, &tx, &ty);
    GFX_Start(2, (GFX_Params){.shape = GX_LINES, .size = 12});
    GFX_AddVtx(cx, cy, 0, stick);
    GFX_AddVtx(cx + tx * rx, cy + ty * ry, 0, stick);
}

/* Bottom half of the octagonal gate, closed by a flat top edge through the
 * pivot (cx, cy). Wavedashes always point down, so the top half is never used;
 * any upward component is flattened onto the top edge. */
static void DrawHalfStickDiagram(float cx, float cy, float rx, float ry, Vec2 direction)
{
    static const Vec2 gate[5] = {
        {1, 0}, {.70710678f, -.70710678f}, {0, -1}, {-.70710678f, -.70710678f}, {-1, 0},
    };
    if (rx <= 0 || ry <= 0) return;
    GXColor outline = {180, 190, 205, 255}, stick = {255, 255, 255, 255};
    GFX_Start(10, (GFX_Params){.shape = GX_LINES, .size = 6});
    for (unsigned i = 0; i < countof(gate); ++i) {
        Vec2 a = gate[i], b = gate[(i + 1) % countof(gate)];
        GFX_AddVtx(cx + a.X * rx, cy + a.Y * ry, 0, outline);
        GFX_AddVtx(cx + b.X * rx, cy + b.Y * ry, 0, outline);
    }
    float tx, ty;
    OSD_StickTip(direction.X, direction.Y > 0 ? 0 : direction.Y, &tx, &ty);
    GFX_Start(2, (GFX_Params){.shape = GX_LINES, .size = 12});
    GFX_AddVtx(cx, cy, 0, stick);
    GFX_AddVtx(cx + tx * rx, cy + ty * ry, 0, stick);
}

/* Draw in text-local coordinates so queue animation, layout and deletion all
 * use the same transform as the number. No texture or font glyph is needed.
 * (x, y) is the diagram's visual center. */
void OSD_DrawStickDiagram(Text *text, float x, float y, Vec2 direction)
{
    float sx = text->viewport_scale.X, sy = text->viewport_scale.Y;
    /* Full octagon (24x24), kept for swapping back:
    DrawStickDiagram(text->trans.X + x * sx, -text->trans.Y - y * sy,
        12.f * sx, 12.f * sy, direction);
    */
    /* Half octagon (30x15): larger radius in less height, with the pivot raised
     * half a radius so the shape stays centered on the angle row. */
    const float r = 15.f;
    DrawHalfStickDiagram(text->trans.X + x * sx, -text->trans.Y - (y - r / 2) * sy,
        r * sx, r * sy, direction);
}

void HUD_DrawTris(Tri *tris, GXColor *colors, int count)
{
    HUDCamData *cam_data = stc_event_vars.hudcam_gobj->userdata;
    if (cam_data->hide) return;

    COBJ *prev_camera = COBJ_GetCurrent();
    CObj_SetCurrent(stc_event_vars.hudcam_gobj->hsd_object);

    GFX_Start(count * 3, (GFX_Params) { .shape = GX_TRIANGLES });
    for (int i = 0; i < count; ++i) {
        GXColor color = colors[i];
        Tri *tri = &tris[i];
        GFX_AddVtx((*tri)[0].X, (*tri)[0].Y, 0.f, color);
        GFX_AddVtx((*tri)[1].X, (*tri)[1].Y, 0.f, color);
        GFX_AddVtx((*tri)[2].X, (*tri)[2].Y, 0.f, color);
    }

    CObj_SetCurrent(prev_camera);
}

void HUD_DrawRects(Rect *rects, GXColor *colors, int count)
{
    HUDCamData *cam_data = stc_event_vars.hudcam_gobj->userdata;
    if (cam_data->hide) return;

    COBJ *prev_camera = COBJ_GetCurrent();
    CObj_SetCurrent(stc_event_vars.hudcam_gobj->hsd_object);

    GFX_Start(count * 4, (GFX_Params) { .shape = GX_QUADS });
    for (int i = 0; i < count; ++i) {
        GXColor color = colors[i];

        Rect *rect = &rects[i];
        float x1 = rect->x;
        float y1 = rect->y;
        float x2 = x1 + rect->w;
        float y2 = y1 + rect->h;

        GFX_AddVtx(x1, y1, 0.f, color);
        GFX_AddVtx(x1, y2, 0.f, color);
        GFX_AddVtx(x2, y2, 0.f, color);
        GFX_AddVtx(x2, y1, 0.f, color);
    }

    CObj_SetCurrent(prev_camera);
}

void HUD_DrawTextEx(
    const char *text, Rect *pos, float size,
    GXColor text_color, GXColor border_color,
    float border_offset, int align
) {
    HUDCamData *hud = stc_event_vars.hudcam_gobj->userdata;
    
    // skip if already used up entire text cache
    if (hud->text_cache_used == countof(hud->text_cache))
        return;

    // create text if it doesn't exist
    Text **text_ptr = &hud->text_cache[hud->text_cache_used++];
    if (*text_ptr == 0) {
        Text *new_text = Text_CreateText(2, hud->canvas);
        *text_ptr = new_text;
        new_text->kerning = 1;
        new_text->align = align;
        new_text->use_aspect = 1;
        new_text->aspect.X = 80;
        new_text->viewport_scale.X = 0.1f;
        new_text->viewport_scale.Y = 0.1f;
        Text_AddSubtext(new_text, 0, 0, "");
        Text_AddSubtext(new_text, 0, 0, "");
        Text_AddSubtext(new_text, 0, 0, "");
        Text_AddSubtext(new_text, 0, 0, "");
        Text_AddSubtext(new_text, 0, 0, "");
    }

    Text *hud_text = *text_ptr;

    for (int i = 0; i < 4; ++i)
        Text_SetColor(hud_text, i, &border_color);
    Text_SetColor(hud_text, 4, &text_color);

    hud_text->hidden = false;
    float x = pos->x * 10.f + pos->w * 5.f;
    float y = pos->y * -10.f + pos->h * -5.f - 25.f;
    
    if (border_offset != 0.f && border_color.a != 0) {
        for (int i = 0; i < 4; ++i) {
            Text_SetText(hud_text, i, text);
            Text_SetScale(hud_text, i, size, size);
        }
    } else {
        for (int i = 0; i < 4; ++i)
            Text_SetText(hud_text, i, "");
    }

    Text_SetText(hud_text, 4, text);
    Text_SetScale(hud_text, 4, size, size);
    Text_SetPosition(hud_text, 0, x-border_offset, y-border_offset);
    Text_SetPosition(hud_text, 1, x+border_offset, y-border_offset);
    Text_SetPosition(hud_text, 2, x-border_offset, y+border_offset);
    Text_SetPosition(hud_text, 3, x+border_offset, y+border_offset);
    Text_SetPosition(hud_text, 4, x, y);
}

void HUD_DrawText(const char *text, Rect *pos, float size)
{
    HUD_DrawTextEx(
        text, pos, size,
        (GXColor) {255,255,255,255}, (GXColor) {0,0,0,255},
        1.f, 1
    );
}

static const Vec2 info_item_vtx[] = {
    { 1.f, 5.f },    // 0: top left
    { 0.f, 2.5f },    // 1: mid left
    { 0.f, 0.f },    // 2: bottom left
    { 9.f, 5.f },    // 3: top right
    { 9.f, 2.5f },    // 4: mid right
    { 9.f, 0.f },    // 5: bottom right
    { 0.2f, 2.5f },   // 6: mid left (inset)
    { 0.2f, 0.2f },  // 7: bottom left (inset)
    { 9.f, 0.2f },   // 8: bottom right (inset)
};
static const u8 info_item_quad_grey_idx[] = {
    0, 1, 4, 3,
    1, 2, 7, 6,
    2, 7, 8, 5,
};
static const u8 info_item_quad_black_idx[] = {
    6, 7, 8, 4
};
static const Rect info_item_label_rect = { 0.8f, 2.5f, 8.6f, 2.5f };
static const Rect info_item_info_rect = { 0.0f, 0.0f, 9.6f, 2.5f };

void HUD_DrawInfoPanel(const char **label, const char **info, int count) {
    HUD_DrawInfoPanelWithStick(label, info, count, -1, 0);
}

void HUD_DrawInfoPanelWithStick(const char **label, const char **info, int count,
    int stick_row, const Vec2 *direction) {
    HUDCamData *cam_data = stc_event_vars.hudcam_gobj->userdata;
    if (cam_data->hide) return;
    COBJ *prev_camera = COBJ_GetCurrent();
    CObj_SetCurrent(stc_event_vars.hudcam_gobj->hsd_object);

    float x = 18.f;
    float y = 9.f;
    GXColor grey = { 130, 130, 130, 180 };
    GXColor black = { 0, 0, 0, 180 };

    int vtx_count = countof(info_item_quad_grey_idx)*count // info model (grey)
        + countof(info_item_quad_black_idx)*count // info model (black)
        + /* border */ 16;
    
    // we could use indexed quads + non-direct grey here, but that's just a minor gain
    GFX_Start(vtx_count, (GFX_Params) { .shape = GX_QUADS });

    // draw info row
    float cur_y = y;
    for (int info_i = 0; info_i < count; ++info_i) {
        for (u32 vtx_i = 0; vtx_i < countof(info_item_quad_grey_idx); ++vtx_i) {
            Vec2 pos = info_item_vtx[info_item_quad_grey_idx[vtx_i]];
            GFX_AddVtx(x + pos.X, cur_y + pos.Y, 0, grey);
        }
        for (u32 vtx_i = 0; vtx_i < countof(info_item_quad_black_idx); ++vtx_i) {
            Vec2 pos = info_item_vtx[info_item_quad_black_idx[vtx_i]];
            GFX_AddVtx(x + pos.X, cur_y + pos.Y, 0, black);
        }
        
        Rect label_rect = info_item_label_rect;
        label_rect.x += x;
        label_rect.y += cur_y;
        if (info_i != stick_row) HUD_DrawTextEx(
            label[info_i], &label_rect, 0.5f,
            (GXColor) {0,0,0,255}, (GXColor) {0,0,0,0},
            0, 1
        );

        Rect info_rect = info_item_info_rect;
        info_rect.x += x;
        info_rect.y += cur_y;
        if (info_i == stick_row) {
            // Share the existing tile with the number at its original font size.
            info_rect.x += 2.4f;
            info_rect.y += 1.25f;
            info_rect.w -= 2.4f;
        }
        HUD_DrawTextEx(
            info[info_i], &info_rect, 0.5f,
            (GXColor) {220,220,220,255}, (GXColor) {0,0,0,0},
            0, 1
        );

        cur_y -= 5.5f;
    }

    // draw border
    float x0 = x - 0.7f;
    float x1i = x + 9.f;
    float y0 = y + 0.5f + 5.f;
    float y1 = y0 - 5.5f*count - 0.5f;
    float x0i = x0 + 0.3f;
    float x1 = x1i + 0.4f;
    float y0i = y0 - 0.3f;
    float y1i = y1 + 0.3f;

    GFX_AddVtx(x0, y0, 0, grey);
    GFX_AddVtx(x0, y1, 0, grey);
    GFX_AddVtx(x0i, y1i, 0, grey);
    GFX_AddVtx(x0i, y0i, 0, grey);

    GFX_AddVtx(x1, y0, 0, grey);
    GFX_AddVtx(x1, y1, 0, grey);
    GFX_AddVtx(x1i, y1i, 0, grey);
    GFX_AddVtx(x1i, y0i, 0, grey);

    GFX_AddVtx(x0, y0, 0, grey);
    GFX_AddVtx(x1, y0, 0, grey);
    GFX_AddVtx(x1i, y0i, 0, grey);
    GFX_AddVtx(x0i, y0i, 0, grey);

    GFX_AddVtx(x0, y1, 0, grey);
    GFX_AddVtx(x1, y1, 0, grey);
    GFX_AddVtx(x1i, y1i, 0, grey);
    GFX_AddVtx(x0i, y1i, 0, grey);

    if (stick_row >= 0 && stick_row < count) {
        Vec2 stick = direction ? *direction : (Vec2){0, 0};
        /* Full octagon (1.8x1.8), kept for swapping back:
        DrawStickDiagram(x + 1.65f, y - stick_row * 5.5f + 2.5f, .9f, .9f, stick);
        */
        /* Half octagon (2.2x1.1), pivot raised half a radius to stay centered
         * on the row; 2.2 wide still clears the number at +2.4. */
        const float r = 1.1f;
        DrawHalfStickDiagram(x + 1.65f, y - stick_row * 5.5f + 2.5f + r / 2, r, r, stick);
    }
    CObj_SetCurrent(prev_camera);
}

static float log_size = 1.f;
static float log_padding = 0.1f;
static float log_y_pos = 15.f;
static GXColor log_background_color = { 20, 20, 20, 255 };
static float action_key_size = 15.f;
static float action_key_size_decrement = 1.2f;
static float action_key_y_pos = 15.f;
static float action_key_height = 6.f;

Rect HUD_DrawActionLogBar(u8 *action_log, GXColor *color_lookup, int log_count) {
    Rect rects[log_count + 1];
    GXColor colors[log_count + 1];
    
    float rect_count = (float)log_count;
    float w = rect_count * log_size + (rect_count + 1.f) * log_padding;
    
    Rect background = { -w/2.f, log_y_pos, w, log_size + log_padding*2.f }; 
    rects[0] = background;
    colors[0] = log_background_color;

    RectShrink(&background, log_padding);
    Rect ret = background;
    
    for (int i = 0; i < log_count; ++i) {
        RectSplitL(&rects[i+1], &background, log_size, log_padding);
        colors[i+1] = color_lookup[action_log[i]];
    }

    HUD_DrawRects(rects, colors, log_count + 1);

    return ret;
}

void HUD_DrawActionLogKey(char **action_names, GXColor *action_colors, int action_count) {
    Rect rects[action_count*2];
    GXColor colors[action_count*2];

    float action_count_f = (float)action_count;
    float size = action_key_size - action_count_f * action_key_size_decrement;
    float w = action_count_f * size;
    Rect action_table_row = { -w/2.f, action_key_y_pos, w, action_key_height };

    Rect cur_rect;
    for (int i = 0; i < action_count; ++i) {
        RectSplitL(&cur_rect, &action_table_row, size, 0);
        HUD_DrawText(action_names[i], &cur_rect, 0.34f);

        RectCentreW(&cur_rect, log_size + log_padding);
        RectCentreH(&cur_rect, log_size + log_padding);
        cur_rect.y += 2.f;
        rects[i*2+0] = cur_rect;

        RectShrink(&cur_rect, log_padding);
        rects[i*2+1] = cur_rect;

        colors[i*2+0] = log_background_color;
        colors[i*2+1] = action_colors[i];
    }
    
    HUD_DrawRects(rects, colors, action_count * 2);
}

///////////////////////
/// Event Functions ///
///////////////////////

/* Whether an event's CPU can be either form: yours to pick from the whole cast.
 * Edgeguard's list stands for Sheik: only she has a recovery there. */
static int Events_CpuFormFree(EventDesc *event) {
    return event->CSSType == SLCHRKIND_TRAINING && event->cpuKind == -1 && event->allowed_characters.cpu == -1;
}

static int TeamCostume(int c_kind, int team) {
    if (team == TEAMKIND_BLUE) return CSS_GetCostumeBlue(c_kind);
    if (team == TEAMKIND_GREEN) return CSS_GetCostumeGreen(c_kind);
    return CSS_GetCostumeRed(c_kind);
}

/* The Doubles events, Grab Punish Practice and Passing Practice CPU Partner,
 * are always a team match of you, a teammate CPU and an enemy CPU. The CPU on
 * your team is the teammate (their CSS keeps that to one), or else the first
 * CPU; the next CPU is the enemy, on another team. Anyone else sits out.
 * Everyone wears their team's costume. All three events share the saved teams.
 * Passing Practice Co-op (human_partner) is the same with the next human as
 * your teammate: the first CPU is the enemy. */
static void TwoVsOne_PrepareMatch(MatchInit *match, bool human_partner) {
    PlayerData *players = match->playerData;
    int hmn = -1, mate = -1, enemy = -1;
    for (int i = 0; i < 4; i++)
        players[i].c_kind = Settings_DoorCharacter(i, players[i].c_kind);
    for (int i = 0; i < 6 && hmn < 0; i++)
        if (players[i].p_kind == PKIND_HMN) hmn = i;
    if (hmn < 0) return;
    int was_teams = match->is_teams;
    int team = was_teams ? players[hmn].team : TEAMKIND_RED;
    if (team > TEAMKIND_GREEN) team = TEAMKIND_RED;
    for (int i = hmn + 1; i < 6 && human_partner && mate < 0; i++)
        if (players[i].p_kind == PKIND_HMN) mate = i;
    for (int i = 0; i < 6 && was_teams && !human_partner && mate < 0; i++)
        if (players[i].p_kind == PKIND_CPU && players[i].team == team) mate = i;
    for (int i = 0; i < 6; i++) {
        if (players[i].p_kind != PKIND_CPU || i == mate) continue;
        if (mate < 0 && !human_partner) mate = i;
        else if (enemy < 0) enemy = i;
    }

    int count = 0;
    for (int i = 0; i < 6; i++) {
        PlayerData *player = &players[i];
        if (i != hmn && i != mate && i != enemy) {
            player->p_kind = PKIND_NONE;
            continue;
        }
        if (i != enemy)
            player->team = team;
        else if (!was_teams || player->team == team || player->team > TEAMKIND_GREEN)
            player->team = (team + 1) % 3;
        player->costume = TeamCostume(player->c_kind, player->team);
        count++;
    }
    match->is_teams = 1;
    match->hudPos = count;

    // The next time, grabpunish_css.c and coop_passing_css.c start from these teams.
    Settings_Set(TM_SETTING_GRAB_PUNISH, TM_GP_YOUR_TEAM, team);
    if (enemy >= 0)
        Settings_Set(TM_SETTING_GRAB_PUNISH, TM_GP_ENEMY_TEAM, players[enemy].team);
}

void EventInit(int page, int eventID, MatchInit *matchData)
{

    /*
    This function runs when leaving the main menu/css and handles
    setting up the match information, such as rules, players, stage.
    All of this data comes from the EventDesc in events.c
    */

    // get event pointer
    EventDesc *event = GetEventDesc(page, eventID);
    EventMatchData *eventMatchData = event->matchData;

    if (event->CSSType == SLCHRKIND_VS)
        memcpy(matchData, &(*stc_css_minorscene)->vs_data.match_init, sizeof(*matchData));

    //Init default match info
    matchData->timer_unk2 = 0;
    matchData->unk2 = 1;
    matchData->unk7 = 1;
    matchData->isCheckStockSteal = 1;
    matchData->unk1f = 3;
    matchData->no_check_end = 1;
    matchData->itemFreq = MATCH_ITEMFREQ_OFF;
    matchData->onStartMelee = EventLoad;
    matchData->isCheckForLRAStart = true;
    matchData->isHidePauseHUD = true;
    matchData->isDisablePause = true;

    //Copy event's match info struct
    matchData->timer = eventMatchData->timer;
    matchData->matchType = eventMatchData->matchType;
    matchData->hideGo = eventMatchData->hideGo;
    matchData->hideReady = eventMatchData->hideReady;
    matchData->isCreateHUD = eventMatchData->isCreateHUD;
    matchData->timerRunOnPause = eventMatchData->timerRunOnPause;
    matchData->isCheckForZRetry = eventMatchData->isCheckForZRetry;
    matchData->isShowScore = eventMatchData->isShowScore;
    matchData->isRunStockLogic = eventMatchData->isRunStockLogic;
    matchData->no_hit = eventMatchData->isDisableHit;
    matchData->timer_seconds = eventMatchData->timerSeconds;

    Preload *preload = Preload_GetTable();

    /* An in-event stage or fighter change retries straight into this scene,
     * without the CSS/SSS. Queue the new choices here, during match prep, as
     * native event prep does; TM's EventInit hook skips that native code.
     * Carried state and an in-event CPU choice belong to that event only. */
    int restarting = restart_pending;
    restart_pending = 0;
    if (!restarting) {
        event_carry.tag = 0;
        restart_exact_cpu = 0;
    }
    int new_stage = restarting && restart_stage >= 0 && event->stage == -1;
    int new_fighters = restarting && (restart_fighters[0].kind >= 0 || restart_fighters[1].kind >= 0);
    if (new_stage || new_fighters) {
        /* The preload heap closes gaps by sliding files down, which corrupts
         * files already initialized for the last match (e.g. the stage above
         * a replaced costume). As the native event retry with new fighters
         * does, drop every cached match file, then queue the match again so
         * it all reloads from disc. */
        u32 table[sizeof(preload->queued) / 4];
        for (int i = 0; i < (int)countof(table); ++i) table[i] = ((u32 *)&preload->queued)[i];
        Preload_Invalidate();
        for (int i = 0; i < (int)countof(table); ++i) ((u32 *)&preload->queued)[i] = table[i];
        for (int i = 0; i < 2; ++i) {
            if (restart_fighters[i].kind < 0) continue;
            // Kind and costume only: the slot's other bytes (e.g. Kirby's copy abilities) stay.
            preload->queued.fighters[i].kind = restart_fighters[i].kind;
            preload->queued.fighters[i].costume = restart_fighters[i].costume;
            if (i == 1) restart_exact_cpu = 1;
            else Settings_Set(TM_SETTING_DOOR_ZELDA, 0, restart_fighters[i].kind == CKIND_ZELDA);
        }
        if (new_stage) preload->queued.stage = restart_stage;
        Preload_Update();
    }
    restart_fighters[0].kind = restart_fighters[1].kind = -1;
    restart_stage = -1;

    if (event->CSSType != SLCHRKIND_VS) {
        // Determine player ports
        u8 hmn_port = *stc_css_hmnport + 1;
        u8 cpu_port = *stc_css_cpuport + 1;

        // Initialize all player data
        for (int i = 0; i < 6; i++) {
          CSS_InitPlayerData(&matchData->playerData[i]);
          matchData->playerData[i].stocks = 1;
        }

        // Update the player's nametag ID and rumble
        u8 nametag = stc_memcard->EventBackup.nametag;
        matchData->playerData[0].nametag = nametag;
        matchData->playerData[0].isRumble = CSS_GetNametagRumble(0, nametag);

        // Determine the CPU
        s32 cpu_kind = event->cpuKind;
        s32 cpu_costume = 0;
        if (cpu_kind == -1 && event->CSSType == SLCHRKIND_TRAINING) {
            cpu_kind = preload->queued.fighters[1].kind;
            cpu_costume = preload->queued.fighters[1].costume;
        }

        // Picked in-event, the CPU stays as chosen.
        if (cpu_kind == CKIND_ZELDA && !restart_exact_cpu)
            cpu_kind = Events_CpuFormFree(event) ? Settings_DoorCharacter(1, cpu_kind) : CKIND_SHEIK;

        if (cpu_kind != -1) {
            matchData->playerData[1].costume = cpu_costume;
            matchData->playerData[1].c_kind = cpu_kind;
            matchData->playerData[1].p_kind = PKIND_CPU;
            matchData->playerData[1].portNumberOverride = cpu_port;
        }
        
        matchData->playerData[0].c_kind = Settings_DoorCharacter(0, preload->queued.fighters[0].kind);
        matchData->playerData[0].costume = preload->queued.fighters[0].costume;
        matchData->playerData[0].p_kind = PKIND_HMN;
        matchData->playerData[0].portNumberOverride = hmn_port;

        // Force Popo if required
        if (event->force_sopo && matchData->playerData[0].c_kind == CKIND_ICECLIMBERS) {
            matchData->playerData[0].c_kind = CKIND_POPO;
        }

        // Determine the correct HUD position for this amount of players
        int hudPos = 0;
        for (int i = 0; i < 6; i++)
        {
            if (matchData->playerData[i].p_kind != PKIND_NONE)
                hudPos++;
        }
        matchData->hudPos = hudPos;
    }

    if (event == &GrabPunish || event == &Passing || event == &CoopPassing)
        TwoVsOne_PrepareMatch(matchData, event == &CoopPassing);

    // set to enter fall on match start
    for (int i = 0; i < 6; i++)
        matchData->playerData[i].isEntry = false;

    // Determine the Stage
    if (event->stage == -1) {
        matchData->stage = preload->queued.stage;
    } else {
        matchData->stage = event->stage;
    }
};

static void LegacyEventUpdate(void)
{
    // Legacy events use native pause handling, which otherwise requires pausing
    // before LRAS. The per-frame callback also runs during active gameplay.
    if (stc_match->state == 3)
        return;
    if (Event_CheckExitInput()) {
        Memcard_SaveIfChanged();
        stc_match->state = 3;
        Match_EndVS();
        return;
    }
    Develop_UpdateMatchHotkeys();
}

void StartOSDs(void)
{
    // Every event load calls this. Menu-backed events install their own update
    // callback afterward so their normal Exit callbacks still own cleanup.
    stc_hsd_update->onFrame = LegacyEventUpdate;

    // Add OSD callback
    // Very low priority of 20, runs after everything else
    GOBJ *osd_gobj = GObj_Create(0, 7, 0);
    GObj_AddProc(osd_gobj, OSD_Think, 20);

}

void EventLoad(void)
{
    StartOSDs();

    // get this event
    int page = Settings_Get(TM_SETTING_EVENT_PAGE, 0);
    int eventID = stc_memcard->EventBackup.event;
    EventDesc *event_desc = GetEventDesc(page, eventID);
    evFunction *evFunction = &stc_event_vars.evFunction;

    // clear evFunction
    memset(evFunction, 0, sizeof(*evFunction));

    // append extension
    static char *extension = "TM/%s.dat";
    char buffer[20];
    sprintf(buffer, extension, event_desc->eventFile);

    // load this events file
    HSD_Archive *archive = MEX_LoadRelArchive(buffer, evFunction, "evFunction");
    stc_event_vars.event_archive = archive;

    // Create this event's gobj
    int pri = event_desc->callbackPriority;
    void *cb = evFunction->Event_Think;
    GOBJ *gobj = GObj_Create(0, 7, 0);
    void *userdata = calloc(EVENT_DATASIZE);
    GObj_AddUserData(gobj, 4, HSD_Free, userdata);
    GObj_AddProc(gobj, cb, pri);
    
    // store pointer to the event's data
    *(EventDesc **)userdata = event_desc;

    // Create a gobj to track match time
    stc_event_vars.game_timer = 0;
    GOBJ *timer_gobj = GObj_Create(0, 7, 0);
    GObj_AddProc(timer_gobj, Event_IncTimer, 0);

    // init savestate struct
    stc_savestate = calloc(sizeof(Savestate_v1));
    stc_savestate->is_exist = 0;
    stc_event_vars.savestate = stc_savestate;

    // disable hazards if enabled. The Training Lab keeps Randall: its Stage
    // Options turn him off without losing his timing (lab.c).
    if (event_desc->disable_hazards == 1)
        Hazards_Disable(event_desc == &Lab);

    // Store update function
    HSD_Update *update = stc_hsd_update;
    update->onFrame = EventUpdate;
    
    // Init static structure containing event variables
    stc_event_vars.event_desc = event_desc;
    stc_event_vars.event_gobj = gobj;

    // init the pause menu
    GOBJ *menu_gobj = EventMenu_Init(*evFunction->menu_start);
    stc_event_vars.menu_gobj = menu_gobj;
    
    // init HUD camera
    GOBJ *hudcam_gobj = GObj_Create(19, 20, 0);
    stc_event_vars.hudcam_gobj = hudcam_gobj;
    COBJDesc ***dmgScnMdls = Archive_GetPublicAddress(*stc_ifall_archive, (void *)0x803f94d0);
    COBJDesc *cam_desc = dmgScnMdls[1][0];
    COBJ *hud_cobj = COBJ_LoadDesc(cam_desc);
    HUDCamData *cam_data = HSD_MemAlloc(sizeof(HUDCamData));
    *cam_data = (HUDCamData) {
        .hide = false,
        .canvas = Text_CreateCanvas(2, hudcam_gobj, 14, 15, 0, GXLINK_HUD, 81, 19),
    };
    GObj_AddUserData(hudcam_gobj, 4, HSD_Free, cam_data);
    GObj_AddObject(hudcam_gobj, R13_U8(-0x3E55), hud_cobj);
    GOBJ_InitCamera(hudcam_gobj, HUD_CObjThink, 7);
    hudcam_gobj->cobj_links = 1 << GXLINK_HUD;
    
    // Run this event's init function
    if (evFunction->Event_Init)
        evFunction->Event_Init(gobj);
};

void UpdateDevCamera(void)
{
    MatchCamera *cam = stc_matchcam;

    // Return if camera not in develop mode
    if (cam->cam_kind != 8)
        return;

    int pad_index = Fighter_GetControllerPort(0);
    HSD_Pad *pad = PadGetMaster(pad_index);
    int held = pad->held;
    float x = pad->fsubstickX;
    float y = pad->fsubstickY;

    if (fabs(x) < 0.2)
        x = 0;
    if (fabs(y) < 0.2)
        y = 0;

    if (x != 0 || y != 0)
    {
        COBJ *cobj = Match_GetCObj();

        if (held & HSD_BUTTON_A)
            DevCam_AdjustPan(cobj, x * -1, y * -1);
        else if (held & HSD_BUTTON_Y)
            DevCam_AdjustZoom(cobj, y);
        else if (held & HSD_BUTTON_B)
            DevCam_AdjustRotate(cobj, &cam->devcam_rot, &cam->devcam_pos, x, y);
    }
}

void EventUpdate(void)
{
    // reset text cache for this frame
    HUDCamData *hudcam_data = stc_event_vars.hudcam_gobj->userdata;
    hudcam_data->text_cache_used = 0;
    for (u32 i = 0; i < countof(hudcam_data->text_cache); ++i) {
        Text *t = hudcam_data->text_cache[i];
        if (t)
            t->hidden = true;
    }
    
    // get event info
    GOBJ *menu_gobj = stc_event_vars.menu_gobj;
    if (menu_gobj)
        EventMenu_Update(menu_gobj);

    evFunction *evFunction = &stc_event_vars.evFunction;
    if (evFunction->Event_Update)
        evFunction->Event_Update();

    UpdateDevCamera();

    // This is the vanilla callback. This code handles the vanilla develop.
    // mode shortcuts. We could probably delete it if we want to.
    Develop_UpdateMatchHotkeys();
}

//////////////////////
/// Hook Functions ///
//////////////////////

void TM_ConsoleToggle(GOBJ *gobj)
{
    DevText *text = gobj->userdata;
    text->show_text ^= 1;
    text->show_background ^= 1;
}

/* Whether the console is open. It starts closed: TM_CreateConsole's own
 * toggle closes it, so this follows toggles rather than reading the bits. */
static int console_open;

void TM_ConsoleThink(GOBJ *gobj)
{
    // Disable Dev Debug Menu (Global Overlays & Gameplay) closes the
    // console and keeps L/R + Z from opening it.
    if (Settings_Get(TM_SETTING_FLAG, TM_FLAG_DEBUG_CONSOLE_OFF))
    {
        if (console_open)
        {
            TM_ConsoleToggle(gobj);
            console_open = 0;
        }
        return;
    }

    // Toggle console with L/R + Z
    for (int i = 0; i < 4; i++)
    {
        HSD_Pad *pad = PadGetMaster(i);
        if (pad->held & (HSD_TRIGGER_L | HSD_TRIGGER_R) && (pad->down & HSD_TRIGGER_Z))
        {
            TM_ConsoleToggle(gobj);
            console_open ^= 1;
            break;
        }
    }
}
void TM_CreateConsole(void)
{
    // init dev text
    DevText *text = DevelopText_CreateDataTable(13, 0, 0, 32, 32, HSD_MemAlloc(0x1000));
    DevelopText_Activate(0, text);
    text->show_cursor = 0;
    text->show_text = 0;
    text->show_background = 0;

    GOBJ *gobj = GObj_Create(0, 0, 0);
    GObj_AddUserData(gobj, 4, HSD_Free, text);
    GObj_AddProc(gobj, TM_ConsoleThink, 0);

    GXColor color = {21, 20, 59, 80};
    DevelopText_StoreBGColor(text, &color);
    DevelopText_StoreTextScale(text, 10, 12);
    stc_event_vars.db_console_text = text;
    TM_ConsoleToggle(gobj);
    console_open = 0;
}

void OnFileLoad(HSD_Archive *archive) // this function is run right after TmDt is loaded into memory on boot
{
    // init event menu assets
    stc_event_vars.menu_assets = Archive_GetPublicAddress(archive, "eventMenu");

    // store pointer to static variables
    *event_vars_ptr_loc = &stc_event_vars;
}

void OnSceneChange(void)
{
    Powershield_SceneChange();
    under_fire_active = 0;
    under_fire_camera = 0;
    under_fire_lava_gobj = 0; // Native scene cleanup owns it and the old joints.
    under_fire_lava_hidden_num = 0;
    OSD_SetEventSuppression(0);
    Trails_SceneChange();
    StageOverlay_SceneChange();
    PlayerOverlays_SceneChange();
    ActionCues_SceneChange();
    // Hook exists at 801a4c94
    TM_CreateWatermark();

#if TM_DEBUG
    TM_CreateConsole();
#endif
};

void OnBoot(void)
{
    // OSReport("hi this is boot\n");
};

void OnStartMelee(void)
{
    Powershield_SceneChange();
    Settings_Status();
    Trails_MatchStart();
    StageOverlay_MatchStart();
    PlayerOverlays_MatchStart();
    ActionCues_MatchStart();
    Message_Init();
    Tip_Init();
}

///////////////////////////////
/// Miscellaneous Functions ///
///////////////////////////////

GOBJ *GOBJToID(GOBJ *gobj)
{
    // ensure valid pointer
    if (gobj == 0)
        return (GOBJ *)-1;

    // ensure its a fighter
    if (gobj->entity_class != 4)
        return (GOBJ *)-1;

    // access the data
    FighterData *ft_data = gobj->userdata;
    u8 ply = ft_data->ply;
    u8 ms = ft_data->flags.ms;

    return (GOBJ *)((ply << 4) | ms);
}
FighterData *FtDataToID(FighterData *fighter_data)
{
    // ensure valid pointer
    if (fighter_data == 0)
        return (FighterData *)-1;

    // ensure its a fighter
    if (fighter_data->fighter == 0)
        return (FighterData *)-1;

    // get ply and ms
    u8 ply = fighter_data->ply;
    u8 ms = fighter_data->flags.ms;

    return (FighterData *)((ply << 4) | ms);
}
JOBJ *BoneToID(FighterData *fighter_data, JOBJ *bone)
{
    // ensure bone exists
    if (bone == 0)
        return (JOBJ *)-1;

    int bone_id = -1;

    // painstakingly look for a match
    for (int i = 0; i < fighter_data->bone_num; i++)
    {
        if (bone == fighter_data->bones[i].joint)
        {
            bone_id = i;
            break;
        }
    }

    // no bone found
    if (bone_id == -1)
        TMLOG("no bone found %x\n", bone);

    return (JOBJ *)bone_id;
}
GOBJ *IDToGOBJ(GOBJ *id_as_ptr)
{
    int id = (int)id_as_ptr;

    // ensure valid pointer
    if (id == -1)
        return (GOBJ *)0;

    // get ply and ms
    u8 ply = (id >> 4) & 0xF;
    u8 ms = id & 0xF;

    // get the gobj for this fighter
    GOBJ *gobj = Fighter_GetSubcharGObj(ply, ms);

    return gobj;
}
FighterData *IDToFtData(FighterData *id_as_ptr)
{
    int id = (int)id_as_ptr;

    // ensure valid pointer
    if (id == -1)
        return 0;

    // get ply and ms
    u8 ply = (id >> 4) & 0xF;
    u8 ms = id & 0xF;

    // get the gobj for this fighter
    GOBJ *gobj = Fighter_GetSubcharGObj(ply, ms);
    FighterData *fighter_data = gobj->userdata;

    return fighter_data;
}
JOBJ *IDToBone(FighterData *fighter_data, JOBJ *id_as_ptr)
{
    int id = (int)id_as_ptr;

    // ensure valid pointer
    if (id == -1)
        return 0;

    // get the bone
    JOBJ *bone = fighter_data->bones[id].joint;

    return bone;
}

void Event_IncTimer(GOBJ *gobj)
{
    stc_event_vars.game_timer++;
}
void TM_CreateWatermark(void)
{
    // create text canvas
    int canvas = Text_CreateCanvas(10, 0, 9, 13, 0, 14, 0, 10);
    
    // create text
    Text *text = Text_CreateText(10, canvas);
    // enable align and kerning
    text->align = 2;
    text->kerning = 1;
    // scale canvas
    text->viewport_scale.X = 0.4;
    text->viewport_scale.Y = 0.4;
    text->trans.X = 615;
    text->trans.Y = 446;

    // print string
    int shadow = Text_AddSubtext(text, 2, 2, TM_VersShort);
    GXColor shadow_color = {0, 0, 0, 0};
    Text_SetColor(text, shadow, &shadow_color);

    int shadow1 = Text_AddSubtext(text, 2, -2, TM_VersShort);
    Text_SetColor(text, shadow1, &shadow_color);

    int shadow2 = Text_AddSubtext(text, -2, 2, TM_VersShort);
    Text_SetColor(text, shadow2, &shadow_color);

    int shadow3 = Text_AddSubtext(text, -2, -2, TM_VersShort);
    Text_SetColor(text, shadow3, &shadow_color);

    Text_AddSubtext(text, 0, 0, TM_VersShort);

    stc_event_vars.watermark = text;
}
void Hazards_Disable(int keep_randall)
{
    // get stage id
    int stage_internal = Stage_ExternalToInternal(Stage_GetExternalID());
    int is_fixwind = 0;

    switch (stage_internal)
    {
    case (GRKIND_STORY):
    {
        // remove shyguy map gobj proc
        GOBJ *shyguy_gobj = Stage_GetMapGObj(3);
        GObj_RemoveProc(shyguy_gobj);

        // remove randall
        if (!keep_randall)
        {
            GOBJ *randall_gobj = Stage_GetMapGObj(RANDALL_MAP_GOBJ);
            Stage_DestroyMapGObj(randall_gobj);
        }

        is_fixwind = 1;

        break;
    }
    case (GRKIND_PSTAD):
    {
        // remove map gobj proc
        GOBJ *map_gobj = Stage_GetMapGObj(2);
        GObj_RemoveProc(map_gobj);

        is_fixwind = 1;

        break;
    }
    case (GRKIND_OLDPU):
    {
        // remove map gobj proc
        GOBJ *map_gobj = Stage_GetMapGObj(7);
        GObj_RemoveProc(map_gobj);

        // remove map gobj proc
        map_gobj = Stage_GetMapGObj(6);
        GObj_RemoveProc(map_gobj);

        // set wind hazard num to 0
        *ftchkdevice_windnum = 0;

        break;
    }
    case (GRKIND_FD):
    {
        // set bg skip flag
        GOBJ *map_gobj = Stage_GetMapGObj(3);
        MapData *map_data = map_gobj->userdata;
        map_data->xc4 |= 0x40;

        // remove on-go function that changes this flag
        StageOnGO *on_go = stc_stage->on_go;
        stc_stage->on_go = on_go->next;
        HSD_Free(on_go);

        break;
    }
    }

    // Certain stages have an essential ragdoll function
    // in their map_gobj think function. If the think function is removed,
    // the ragdoll function must be re-scheduled to function properly.
    if (is_fixwind == 1)
    {
        GOBJ *wind_gobj = GObj_Create(3, 5, 0);
        GObj_AddProc(wind_gobj, Dynamics_DecayWind, 4);
    }
}

// Message Functions
void Message_Init(void)
{
    // create cobj
    GOBJ *cam_gobj = GObj_Create(19, 20, 0);
    COBJDesc *cam_desc = stc_event_vars.menu_assets->hud_cobjdesc;
    COBJ *cam_cobj = COBJ_LoadDescSetScissor(cam_desc);
    cam_cobj->scissor_bottom = MSG_CLIPBOTTOM;
    // init camera
    GObj_AddObject(cam_gobj, R13_U8(-0x3E55), cam_cobj);
    GOBJ_InitCamera(cam_gobj, Message_CObjThink, MSG_COBJLGXPRI);
    cam_gobj->cobj_links = MSG_COBJLGXLINKS;

    // Create manager GOBJ
    GOBJ *mgr_gobj = GObj_Create(0, 7, 0);
    MsgMngrData *mgr_data = calloc(sizeof(MsgMngrData));
    GObj_AddUserData(mgr_gobj, 4, HSD_Free, mgr_data);
    GObj_AddProc(mgr_gobj, Message_Manager, 21);

    // create text canvas
    int canvas = Text_CreateCanvas(2, mgr_gobj, 14, 15, 0, MSG_GXLINK, MSGTEXT_GXPRI, 19);
    mgr_data->canvas = canvas;

    // store cobj
    mgr_data->cobj = cam_cobj;

    // store gobj pointer
    stc_msgmgr = mgr_gobj;
    Message_LayoutInit(canvas, cam_cobj);
}
GOBJ *Message_Display(int msg_kind, int queue_num, int msg_color, char *format, ...)
{

    va_list args;

    MsgMngrData *mgr_data = stc_msgmgr->userdata;

    // Create GOBJ
    GOBJ *msg_gobj = GObj_Create(0, 7, 0);
    MsgData *msg_data = calloc(sizeof(MsgData));
    GObj_AddUserData(msg_gobj, 4, HSD_Free, msg_data);
    GObj_AddGXLink(msg_gobj, OSD_MessageGX, MSG_GXLINK, MSG_GXPRI);
    JOBJ *msg_jobj = JOBJ_LoadJoint(stc_event_vars.menu_assets->message);
    GObj_AddObject(msg_gobj, R13_U8(-0x3E55), msg_jobj);
    msg_data->lifetime = MSG_LIFETIME;
    msg_data->kind = OSD_MessageKind(msg_kind);
    msg_data->settings_id = OSD_MessageSettings(msg_kind);
    msg_data->timing_frame = -1;
    msg_data->timing_subtext = OSD_MessageLine(msg_kind);
    msg_data->timing_best = OSD_MessageBestFrame(msg_kind);
    msg_data->timing_failed = OSD_MessageFailed(msg_kind) ? TM_OSD_FAIL_FRAME : 0;
    msg_data->timing_prefix = -1;
    msg_data->queue_num = queue_num;
    msg_data->layout_key = -1;
    msg_data->native_frame = stc_match->time_frames;
    OSDContext_Result(queue_num, msg_data->settings_id);
    if (msg_data->settings_id == 0 && msg_data->kind == 0 && (unsigned)queue_num < 6) {
        GOBJ *fighter = Fighter_GetSubcharGObj(queue_num, 0);
        if (fighter && fighter->userdata) {
            FighterData *data = fighter->userdata;
            float angle = data->TM.tm_union.wavedash.airdodge_angle;
            msg_data->stick_direction = (Vec2){cos(angle), sin(angle)};
            msg_data->stick_angle = 1;
        }
    }
    msg_data->state = MSGSTATE_SHIFT;
    msg_data->anim_timer = MSGTIMER_SHIFT;
    msg_jobj->scale.X = MSGJOINT_SCALE;
    msg_jobj->scale.Y = MSGJOINT_SCALE;
    msg_jobj->scale.Z = MSGJOINT_SCALE;
    msg_jobj->trans.X = MSGJOINT_X;
    msg_jobj->trans.Y = MSGJOINT_Y;
    msg_jobj->trans.Z = MSGJOINT_Z;

    // Create text object
    Text *msg_text = Text_CreateText(2, mgr_data->canvas);
    msg_data->text = msg_text;
    msg_text->kerning = 1;
    msg_text->align = 1;
    msg_text->use_aspect = 1;
    msg_text->color = stc_msg_colors[msg_color];

    // adjust scale
    Vec3 scale = msg_jobj->scale;
    // background scale
    msg_jobj->scale = scale;
    // text scale
    msg_text->viewport_scale.X = (scale.X * 0.01f) * MSGTEXT_BASESCALE;
    msg_text->viewport_scale.Y = (scale.Y * 0.01f) * MSGTEXT_BASESCALE;
    msg_text->aspect.X = MSGTEXT_BASEWIDTH;

    JOBJ_SetMtxDirtySub(msg_jobj);

    // build string
    char buffer[MSG_LINEMAX * MSG_CHARMAX + 1];
    va_start(args, format);
    msg_data->timing_frame = OSD_ReadMessageTimingArgument(args, msg_kind);
    /* Display FF Timing.asm passes (input, window frame, jump frame) when the fastfall came from a jump. */
    if (msg_data->settings_id == OSD_Fastfall && OSD_MessageArgument(msg_kind) == 2)
        msg_data->timing_jump_frame = OSD_ReadTimingArgument(args, 3);
    if (msg_data->timing_frame >= 0 && msg_data->kind != 64) /* JC Shine precedes shine hitlag. */
        msg_data->timing_hitlag = OSDContext_MessageHitlag(queue_num, msg_data->settings_id);
    vsprintf(buffer, format, args);
    va_end(args);
    char *msg = buffer;

    // count newlines
    int line_num = 1;
    int line_length_arr[MSG_LINEMAX];
    char *msg_cursor_prev, *msg_cursor_curr; // declare char pointers
    msg_cursor_prev = msg;
    msg_cursor_curr = strchr(msg_cursor_prev, '\n'); // check for occurrence
    while (msg_cursor_curr != 0)                     // if occurrence found, increment values
    {
        // check if exceeds max lines
        if (line_num >= MSG_LINEMAX)
            assert("MSG_LINEMAX exceeded!");

        // Save information about this line
        line_length_arr[line_num - 1] = msg_cursor_curr - msg_cursor_prev; // determine length of the line
        line_num++;                                                        // increment number of newlines found
        msg_cursor_prev = msg_cursor_curr + 1;                             // update prev cursor
        msg_cursor_curr = strchr(msg_cursor_prev, '\n');                   // check for another occurrence
    }

    // get last lines length
    msg_cursor_curr = strchr(msg_cursor_prev, 0);
    line_length_arr[line_num - 1] = msg_cursor_curr - msg_cursor_prev;
    msg_data->line_count = line_num;

    // copy each line to an individual char array
    for (int i = 0; i < line_num; i++)
    {

        // check if over char max
        u8 line_length = line_length_arr[i];
        if (line_length > MSG_CHARMAX)
            assert("MSG_CHARMAX exceeded!");

        // copy char array
        char msg_line[MSG_CHARMAX + 1];
        memcpy(msg_line, msg, line_length);

        // add null terminator
        msg_line[line_length] = '\0';
        if (i == 0) {
            memcpy(msg_data->layout_title, msg_line, line_length + 1);
            if (msg_data->settings_id == 0) strcpy(msg_data->layout_title, "Wavedash");
        }

        // increment msg
        msg += line_length + 1; // +1 to skip past newline

        // print line
        int y_base = (line_num - 1) * (-MSGTEXT_YOFFSET / 2);
        int y_delta = i * MSGTEXT_YOFFSET;
        Text_AddSubtext(msg_text, 0, y_base + y_delta, msg_line);
    }

    if (!((uint32_t)msg_kind & TM_OSD_DEFER_FORMAT))
        OSD_FormatTiming(msg_data, OSD_MessageInline(msg_kind), (line_num - 1) * (-MSGTEXT_YOFFSET / 2));
    OSD_ApplyMessageStyle(msg_data);

    // Add to queue
    Message_Add(msg_gobj, queue_num);

    return msg_gobj;
}
void Message_Manager(GOBJ *mngr_gobj)
{
    MsgMngrData *mgr_data = mngr_gobj->userdata;

    /* Move existing configurable results into the bank when choosing a stable
     * style. Detach first; Message_LayoutAdd owns replacement/destruction. */
    if (Settings_Get(TM_SETTING_OSD_LAYOUT, 0)) {
        for (int q = 0; q < MSGQUEUE_GENERAL; ++q) {
            GOBJ **queue = mgr_data->msg_queue[q];
            for (int j = MSGQUEUE_SIZE - 1; j >= 0; --j) {
                GOBJ *object = queue[j];
                if (!object || ((MsgData *)object->userdata)->settings_id < 0) continue;
                if (!Message_LayoutImport(object, q)) continue;
                for (int k = j; k < MSGQUEUE_SIZE - 1; ++k) queue[k] = queue[k + 1];
                queue[MSGQUEUE_SIZE - 1] = 0;
            }
        }
    }
    Message_LayoutUpdate();

    // Iterate through each queue
    for (int i = 0; i < MSGQUEUE_NUM; i++)
    {
        GOBJ **msg_queue = mgr_data->msg_queue[i];

        // anim update (time based logic)
        for (int j = MSGQUEUE_SIZE - 1; j >= 0; j--) // iterate through backwards (because deletions)
        {
            GOBJ *this_msg_gobj = msg_queue[j];

            // if message exists
            if (this_msg_gobj)
            {
                MsgData *this_msg_data = this_msg_gobj->userdata;

                // check if the message moved this frame
                if (this_msg_data->orig_index != j)
                {
                    this_msg_data->orig_index = j;              // moved so update this
                    this_msg_data->state = MSGSTATE_SHIFT;      // enter shift
                    this_msg_data->anim_timer = MSGTIMER_SHIFT; // shift timer
                }

                // decrement state timer if above 0
                if (this_msg_data->anim_timer > 0)
                    this_msg_data->anim_timer--;

                switch (this_msg_data->state)
                {
                case (MSGSTATE_WAIT):
                case (MSGSTATE_SHIFT):
                {

                    // increment alive time
                    this_msg_data->alive_timer++;

                    // if lifetime is ended, enter delete state
                    if (this_msg_data->alive_timer >= this_msg_data->lifetime)
                    {
                        // if using frame advance, instantly remove this message
                        if (Pause_CheckStatus(0) == 1)
                        {
                            Message_Destroy(msg_queue, j);
                        }
                        else
                        {
                            this_msg_data->state = MSGSTATE_DELETE;
                            this_msg_data->anim_timer = MSGTIMER_DELETE;
                        }
                    }

                    break;
                }

                case (MSGSTATE_DELETE):
                {

                    // if timer is ended, remove the message
                    if (this_msg_data->anim_timer <= 0)
                    {
                        Message_Destroy(msg_queue, j);
                    }

                    break;
                }
                }
            }
        }

        // position update (update messages' onscreen positions)
        for (int j = 0; j < MSGQUEUE_SIZE; j++)
        {
            GOBJ *this_msg_gobj = msg_queue[j];

            // if message exists
            if (this_msg_gobj)
            {
                MsgData *this_msg_data = this_msg_gobj->userdata;
                Text *this_msg_text = this_msg_data->text;
                JOBJ *this_msg_jobj = this_msg_gobj->hsd_object;

                int osd_pos_type = Settings_Get(TM_SETTING_OSD_POSITION, 0);
                if (osd_pos_type > 3)
                    osd_pos_type = 0;

                Vec3 base_pos;
                Vec2 pos_delta;

                if (osd_pos_type == 0) {
                    // above hud
                    Vec3 *hud_pos = Match_GetPlayerHUDPos(i);

                    base_pos.X = hud_pos->X;
                    base_pos.Y = hud_pos->Y + MSG_HUDYOFFSET;
                    base_pos.Z = hud_pos->Z;
                    pos_delta = stc_msg_queue_offsets_vertical[i];
                } else if (osd_pos_type == 1) {
                    // sides
                    base_pos = stc_msg_queue_pos_sides[i];
                    pos_delta = stc_msg_queue_offsets_vertical[i];
                } else {
                    // top
                    base_pos = stc_msg_queue_pos_top[i];
                    pos_delta = stc_msg_queue_offsets_horizontal[i];
                    if (osd_pos_type == 3) {
                        // top right
                        base_pos.X *= -1;
                        pos_delta.X *= -1;
                    }
                }

                // Get the onscreen position for this queue
                Vec3 this_msg_pos = {0, 0, 0};

                switch (this_msg_data->state)
                {
                case (MSGSTATE_WAIT):
                case (MSGSTATE_SHIFT):
                {

                    // get time
                    float t = ((float)MSGTIMER_SHIFT - this_msg_data->anim_timer) / MSGTIMER_SHIFT;

                    // get initial and final position for animation
                    float final_x = base_pos.X + (float)j * pos_delta.X;
                    float final_y = base_pos.Y + (float)j * pos_delta.Y;
                    float initial_x = base_pos.X + (float)this_msg_data->prev_index * pos_delta.X;
                    float initial_y = base_pos.Y + (float)this_msg_data->prev_index * pos_delta.Y;
                    if (Pause_CheckStatus(0) == 1) { // if using frame advance, do not animate
                        this_msg_pos.X = final_x;
                        this_msg_pos.Y = final_y;
                    } else {
                        this_msg_pos.X = smooth_lerp(t, initial_x, final_x);
                        this_msg_pos.Y = smooth_lerp(t, initial_y, final_y);
                    }

                    Vec3 scale = this_msg_jobj->scale;

                    // BG position
                    this_msg_jobj->trans.X = this_msg_pos.X;
                    this_msg_jobj->trans.Y = this_msg_pos.Y;
                    // text position
                    this_msg_text->trans.X =  this_msg_pos.X + MSGTEXT_BASEX * scale.X * 0.25f;
                    this_msg_text->trans.Y = -this_msg_pos.Y + MSGTEXT_BASEY * scale.Y * 0.25f;

                    // adjust bar
                    JOBJ *bar;
                    JOBJ_GetChild(this_msg_jobj, &bar, 4, -1);
                    bar->trans.X = (float)(this_msg_data->lifetime - this_msg_data->alive_timer) / (float)this_msg_data->lifetime;

                    break;
                }
                case (MSGSTATE_DELETE):
                {
                    // get time
                    float t = this_msg_data->anim_timer / (float)MSGTIMER_DELETE;

                    Vec3 *scale = &this_msg_jobj->scale;
                    Vec3 *pos = &this_msg_jobj->trans;

                    // BG scale
                    scale->Y = smooth_lerp(t,  0.f, 1.f);
                    // text scale
                    this_msg_text->viewport_scale.Y = scale->Y * 0.01f * MSGTEXT_BASESCALE;
                    // text position
                    this_msg_text->trans.Y = -pos->Y + MSGTEXT_BASEY * scale->Y * 0.25f;

                    break;
                }
                }

                JOBJ_SetMtxDirtySub(this_msg_jobj);
            }
        }
    }
}
void Message_EndCombo(int queue_num) {
    if ((unsigned)queue_num >= MSGQUEUE_NUM) return;
    Message_LayoutEndCombo(queue_num);
    MsgMngrData *manager = stc_msgmgr->userdata;
    for (unsigned i = 0; i < MSGQUEUE_SIZE; ++i) {
        GOBJ *gobj = manager->msg_queue[queue_num][i];
        if (!gobj) continue;
        MsgData *msg = gobj->userdata;
        if (msg->settings_id != OSD_ComboCounter) continue;
        msg->lifetime = 60;
        msg->alive_timer = 0;
        Text_SetColor(msg->text, 1, &stc_msg_colors[MSGCOLOR_GREEN]);
    }
}
/* An Act Oo attempt with no result: its OSD's older pop-up leaves now. */
void Message_Retire(int queue_num, int settings_id) {
    if ((unsigned)queue_num >= MSGQUEUE_NUM) return;
    MsgMngrData *manager = stc_msgmgr->userdata;
    for (unsigned i = 0; i < MSGQUEUE_SIZE; ++i) {
        GOBJ *gobj = manager->msg_queue[queue_num][i];
        if (!gobj) continue;
        MsgData *msg = gobj->userdata;
        if (msg->settings_id == settings_id && msg->alive_timer < msg->lifetime) msg->alive_timer = msg->lifetime;
    }
}
void Message_FreeObject(GOBJ *object) {
    MsgData *msg = object->userdata;
    if (msg->layout_timing) Text_Destroy(msg->layout_timing);
    if (msg->layout_footer) Text_Destroy(msg->layout_footer);
    if (msg->text) Text_Destroy(msg->text);
    GObj_Destroy(object);
}
void Message_Destroy(GOBJ **msg_queue, int msg_num)
{
    Message_FreeObject(msg_queue[msg_num]);

    // shift others
    for (int i = msg_num; i < MSGQUEUE_SIZE - 1; i++)
    {
        msg_queue[i] = msg_queue[i + 1];

        // update its prev pos
        GOBJ *this_msg_gobj = msg_queue[i];
        if (this_msg_gobj)
        {
            MsgData *this_msg_data = this_msg_gobj->userdata;
            this_msg_data->prev_index = i + 1; // prev position
        }
    }

    msg_queue[MSGQUEUE_SIZE-1] = 0;
}

void Message_Add(GOBJ *msg_gobj, int queue_num)
{
    if ((unsigned)queue_num >= MSGQUEUE_NUM) { assert("queue_num over!"); return; }
    if (Message_LayoutAdd(msg_gobj, queue_num)) return;
    MsgData *msg_data = msg_gobj->userdata;
    MsgMngrData *mgr_data = stc_msgmgr->userdata;
    GOBJ **msg_queue = mgr_data->msg_queue[queue_num];

    // ensure this queue exists
    if (queue_num >= MSGQUEUE_NUM)
        assert("queue_num over!");

    // msg kind -1 always sticks around
    if (msg_data->kind != -1) {
        // remove any existing messages of this kind
        for (int i = 0; i < MSGQUEUE_SIZE; i++)
        {
            GOBJ *this_msg_gobj = msg_queue[i];

            // if it exists
            if (this_msg_gobj)
            {
                MsgData *this_msg_data = this_msg_gobj->userdata;

                // Remove this message if its of the same kind
                if (OSD_SameReplacement(this_msg_data->kind, this_msg_data->settings_id,
                                        msg_data->kind, msg_data->settings_id))
                {
                    Message_Destroy(msg_queue, i); // remove the message and shift others

                    // if the message we're replacing is the most recent message, instantly
                    // remove the old one and do not animate the new one
                    if (i == 0)
                    {
                        msg_data->state = MSGSTATE_WAIT;
                        msg_data->anim_timer = 0;
                    }
                }
            }
        }
    }

    // first remove last message in the queue
    if (msg_queue[MSGQUEUE_SIZE - 1])
        Message_Destroy(msg_queue, MSGQUEUE_SIZE - 1);

    // shift other messages
    for (int i = MSGQUEUE_SIZE - 2; i >= 0; i--)
    {
        // shift message
        msg_queue[i + 1] = msg_queue[i];

        // update its prev pos
        GOBJ *this_msg_gobj = msg_queue[i + 1];
        if (this_msg_gobj)
        {
            MsgData *this_msg_data = this_msg_gobj->userdata;
            this_msg_data->prev_index = i; // prev position
        }
    }

    // add this new message
    msg_queue[0] = msg_gobj;

    // set prev pos to -1 (slides in)
    msg_data->prev_index = -1;
    msg_data->orig_index = 0;
}
void HUD_CObjThink(GOBJ *gobj)
{
    HUDCamData *cam = gobj->userdata;
    if (!cam->hide && Pause_CheckStatus(1) != 2)
        CObjThink_Common(gobj);
}
void Message_CObjThink(GOBJ *gobj)
{
    if (Pause_CheckStatus(1) != 2)
        CObjThink_Common(gobj);
}

// Tips Functions
void Tip_Init(void)
{
    // init static struct
    memset(&stc_tipmgr, 0, sizeof(TipMgr));

    // create tipmgr gobj
    GOBJ *tipmgr_gobj = GObj_Create(0, 7, 0);
    GObj_AddProc(tipmgr_gobj, Tip_Think, 21);
}
void Tip_Think(GOBJ *gobj)
{
    GOBJ *tip_gobj = stc_tipmgr.gobj;

    // update tip
    if (tip_gobj)
    {
        // update anim
        JOBJ_AnimAll(tip_gobj->hsd_object);

        // update text position
        JOBJ *tip_jobj;
        Vec3 tip_pos;
        JOBJ_GetChild(tip_gobj->hsd_object, &tip_jobj, TIP_TXTJOINT, -1);
        JOBJ_GetWorldPosition(tip_jobj, 0, &tip_pos);
        Text *tip_text = stc_tipmgr.text;
        tip_text->trans.X = tip_pos.X;
        tip_text->trans.Y = -tip_pos.Y;

        // state logic
        switch (stc_tipmgr.state)
        {
        case (0): // in
        {
            // if anim is done, enter wait
            if (JOBJ_CheckAObjEnd(tip_gobj->hsd_object) == 0)
                stc_tipmgr.state = 1; // enter wait

            break;
        }
        case (1): // wait
        {
            // sub timer
            stc_tipmgr.lifetime--;
            if (stc_tipmgr.lifetime <= 0)
            {
                // apply exit anim
                JOBJ *tip_root = tip_gobj->hsd_object;
                JOBJ_RemoveAnimAll(tip_root);
                JOBJ_AddAnimAll(tip_root, stc_event_vars.menu_assets->tip_jointanim[1], 0, 0);
                JOBJ_ReqAnimAll(tip_root, 0);

                stc_tipmgr.state = 2; // enter wait
            }

            break;
        }
        case (2): // out
        {
            // if anim is done, destroy
            if (JOBJ_CheckAObjEnd(tip_gobj->hsd_object) == 0)
            {
                // remove text
                Text_Destroy(stc_tipmgr.text);
                GObj_Destroy(stc_tipmgr.gobj);
                stc_tipmgr.gobj = 0;
            }
            break;
        }
        }
    }
}
int Tip_Display(int lifetime, char *fmt, ...)
{

#define TIP_TXTSIZE 4.7
#define TIP_TXTSIZEX TIP_TXTSIZE * 0.85
#define TIP_TXTSIZEY TIP_TXTSIZE
#define TIP_TXTASPECT 2430
#define TIP_LINEMAX 5
#define TIP_CHARMAX 48

    va_list args;

    // if tip exists
    if (stc_tipmgr.gobj)
    {
        // if tip is in the process of exiting
        if (stc_tipmgr.state == 2)
        {
            // remove text
            Text_Destroy(stc_tipmgr.text);
            GObj_Destroy(stc_tipmgr.gobj);
            stc_tipmgr.gobj = 0;
        }
        // if is active onscreen do nothing
        else
            return 0;
    }

    MsgMngrData *msgmngr_data = stc_msgmgr->userdata; // using message canvas cause there are so many god damn text canvases

    // Create bg
    GOBJ *tip_gobj = GObj_Create(0, 0, 0);
    stc_tipmgr.gobj = tip_gobj;
    GObj_AddGXLink(tip_gobj, GXLink_Common, MSG_GXLINK, 80);
    JOBJ *tip_jobj = JOBJ_LoadJoint(stc_event_vars.menu_assets->tip_jobj);
    GObj_AddObject(tip_gobj, R13_U8(-0x3E55), tip_jobj);

    // account for widescreen
    /*
    float aspect = (msgmngr_data->cobj->projection_param.perspective.aspect / 1.216667) - 1;
    tip_jobj->trans.X += (tip_jobj->trans.X * aspect);
    JOBJ_SetMtxDirtySub(tip_jobj);
    */

    // Create text object
    Text *tip_text = Text_CreateText(2, msgmngr_data->canvas);
    stc_tipmgr.text = tip_text;
    stc_tipmgr.lifetime = lifetime;
    stc_tipmgr.state = 0;
    tip_text->kerning = 1;
    tip_text->align = 0;
    tip_text->use_aspect = 1;

    // adjust text scale
    Vec3 scale = tip_jobj->scale;
    // background scale
    tip_jobj->scale = scale;
    // text scale
    tip_text->viewport_scale.X = scale.X * 0.01f * TIP_TXTSIZEX;
    tip_text->viewport_scale.Y = scale.Y * 0.01f * TIP_TXTSIZEY;
    tip_text->aspect.X = TIP_TXTASPECT / TIP_TXTSIZEX;

    // apply enter anim
    JOBJ_RemoveAnimAll(tip_jobj);
    JOBJ_AddAnimAll(tip_jobj, stc_event_vars.menu_assets->tip_jointanim[0], 0, 0);
    JOBJ_ReqAnimAll(tip_jobj, 0);

    // build string
    char buffer[(TIP_LINEMAX * TIP_CHARMAX) + 1];
    va_start(args, fmt);
    vsprintf(buffer, fmt, args);
    va_end(args);
    char *msg = buffer;

    // count newlines
    int line_num = 1;
    int line_length_arr[TIP_LINEMAX];
    char *msg_cursor_prev, *msg_cursor_curr; // declare char pointers
    msg_cursor_prev = msg;
    msg_cursor_curr = strchr(msg_cursor_prev, '\n'); // check for occurrence
    while (msg_cursor_curr != 0)                     // if occurrence found, increment values
    {
        // check if exceeds max lines
        if (line_num >= TIP_LINEMAX)
            assert("TIP_LINEMAX exceeded!");

        // Save information about this line
        line_length_arr[line_num - 1] = msg_cursor_curr - msg_cursor_prev; // determine length of the line
        line_num++;                                                        // increment number of newlines found
        msg_cursor_prev = msg_cursor_curr + 1;                             // update prev cursor
        msg_cursor_curr = strchr(msg_cursor_prev, '\n');                   // check for another occurrence
    }

    // get last lines length
    msg_cursor_curr = strchr(msg_cursor_prev, 0);
    line_length_arr[line_num - 1] = msg_cursor_curr - msg_cursor_prev;

    // copy each line to an individual char array
    for (int i = 0; i < line_num; i++)
    {
        // check if over char max
        u8 line_length = line_length_arr[i];
        if (line_length > TIP_CHARMAX)
            assert("TIP_CHARMAX exceeded!");

        // copy char array
        char msg_line[TIP_CHARMAX + 1];
        memcpy(msg_line, msg, line_length);

        // add null terminator
        msg_line[line_length] = '\0';

        // increment msg
        msg += line_length + 1; // +1 to skip past newline

        // print line
        int y_delta = i * MSGTEXT_YOFFSET;
        Text_AddSubtext(tip_text, 0, y_delta, msg_line);
    }

    return 1; // tip created
}
void Tip_Destroy(void)
{
    // check if tip exists and isnt in exit state, enter exit
    if (stc_tipmgr.gobj && stc_tipmgr.state != 2)
    {
        // apply exit anim
        JOBJ *tip_root = stc_tipmgr.gobj->hsd_object;
        JOBJ_RemoveAnimAll(tip_root);
        JOBJ_AddAnimAll(tip_root, stc_event_vars.menu_assets->tip_jointanim[1], 0, 0);
        JOBJ_ReqAnimAll(tip_root, 0);
        JOBJ_ForEachAnim(tip_root, 6, 0xfb7f, AOBJ_SetRate, 1, (float)2);

        stc_tipmgr.state = 2; // enter wait
    }
}

///////////////////////////////
/// Member-Access Functions ///
///////////////////////////////

EventDesc *GetEventDesc(int page, int event)
{
    return EventPages[page]->events[event];
}
char *GetEventName(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->eventName;
}
/* show_color: Z is held on the Event Select Screen, so the description box
 * names the event's color instead (Display Custom Event Descriptions.asm). */
char *GetEventDescription(int page, int event, int show_color)
{
    EventDesc *desc = GetEventDesc(page, event);
    char *hint = show_color ? Events_ColorHint(page, event) : 0;
    return hint ? hint : desc->eventDescription;
}
char *GetPageName(int page)
{
    return EventPages[page]->name;
}
char *GetEventFile(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->eventFile;
}
char *GetCSSFile(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->eventCSSFile;
}
int GetPageEventNum(int page)
{
    return EventPages[page]->eventNum - 1;
}
char *GetTMVersShort(void)
{
    return TM_VersShort;
}
char *GetTMVersLong(void)
{
    return TM_VersLong;
}
char *GetTMCompile(void)
{
    return TM_Compile;
}
int GetPageNum(void)
{
    return countof(EventPages) - 1;
}
u8 GetCSSType(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->CSSType;
}
u8 GetIsSelectStage(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->stage == -1;
}
s8 GetCPUFighter(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->cpuKind;
}
s16 GetStage(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->stage;
}
u8 GetScoreType(int page, int event)
{
    EventDesc *desc = GetEventDesc(page, event);
    return desc->scoreType;
}
int GetPageEventOffset(int pageID) {
    int eventIndex = 0;
    // Add the number of events for each previous page
    for(int i = 0; i < pageID; i++) {
        eventIndex += EventPages[i]->eventNum;
    }
    return eventIndex;
}
int GetJumpTableOffset(int pageID, int eventID) {
    EventDesc *desc = GetEventDesc(pageID, eventID);
    return desc->jumpTableIndex;
}
AllowedCharacters *GetEventCharList(int eventID,int pageID) {
    EventDesc *desc = GetEventDesc(pageID, eventID);
    return &desc->allowed_characters;
}

/* Z on the character select: the Zelda icon is Sheik until you choose Zelda.
 * Melee has no Sheik portrait, so the door's name is what changes. A held puck
 * picks the door, and otherwise your own, then any other door on the icon. */
#define CSS_ICON_COUNT 25
static int form_doors, form_cpu_locked, form_icon;

static int FormDoorOpen(int door) {
    MnSlChrDoor *css_door = &stc_css_data->doors[door];
    return css_door->sel_icon == form_icon && css_door->p_kind != PKIND_NONE;
}
static int FormDoorLocked(int door) { return door == 1 && form_cpu_locked; }
static int FormTarget(int own_door, CSSCursor *cursor) {
    int held = cursor->state == SLCHRCUR_HOLD && cursor->puck < form_doors ? cursor->puck : -1;
    if (held >= 0)
        return FormDoorOpen(held) && !FormDoorLocked(held) ? held : -1;
    if (FormDoorOpen(own_door) && !FormDoorLocked(own_door))
        return own_door;
    for (int door = 0; door < form_doors; door++)
        if (FormDoorOpen(door) && !FormDoorLocked(door))
            return door;
    return -1;
}
/* The door a port's Z changes, or -1. The solo select has one cursor, yours. */
static int FormPortTarget(int port, int solo) {
    if (solo && port != *stc_css_hmnport)
        return -1;
    return FormTarget(solo ? 0 : port, stc_css_cursors[solo ? 0 : port]);
}

/* A hint under the name of each door Z would change, naming the form it
 * changes to. It sits in the nameplate's base, below the name's line: both
 * the solo and the team select have room there (KO stars only show for a
 * nametag with VS wins). It's centered on the name, which centers itself in
 * its box, and squeezes rather than run past a little more than that box. */
#define FORM_HINT_SCALE 0.045f
#define FORM_HINT_GAP 0.4f
#define FORM_HINT_WIDTH 1.4f
static Text *form_hints[4];
static int form_hint_zelda[4];
static GXColor form_hint_color = {255, 211, 0, 255};

static void FormHint_Update(int door, int show) {
    Text *hint = form_hints[door];
    MnSlChrTagData *tag = stc_css_data->tags[door].tag_data;
    Text *name = tag->name;
    show = show && !tag->state && !name->hidden; // Not over an open nametag list.
    hint->hidden = !show;
    if (!show)
        return;
    int zelda = Settings_Get(TM_SETTING_DOOR_ZELDA, door) != 0;
    if (zelda != form_hint_zelda[door]) {
        form_hint_zelda[door] = zelda;
        Text_SetText(hint, 0, zelda ? "Press Z for Sheik" : "Press Z for Zelda");
        Text_SetColor(hint, 0, &form_hint_color);
    }
    float name_width = name->aspect.X * name->viewport_scale.X;
    hint->trans.X = name->trans.X + name_width / 2;
    hint->trans.Y = name->trans.Y + 32 * name->viewport_scale.Y + FORM_HINT_GAP;
    hint->trans.Z = name->trans.Z;
    hint->aspect.X = FORM_HINT_WIDTH * name_width / FORM_HINT_SCALE;
}

static void FormToggle_Think(GOBJ *gobj) {
    int solo = *stc_css_maxply == 1;
    for (int port = 0; port < 4; port++) {
        if (!(stc_css_pad[port].down & HSD_TRIGGER_Z))
            continue;
        int door = FormPortTarget(port, solo);
        if (door < 0)
            continue;
        int zelda = !Settings_Get(TM_SETTING_DOOR_ZELDA, door);
        Settings_Set(TM_SETTING_DOOR_ZELDA, door, zelda);
        CSS_UpdateCSP(door); // Puts the native name back; Sheik's goes over it below.
        CSS_PlayFighterName(zelda ? CKIND_ZELDA : CKIND_SHEIK);
    }
    for (int door = 0; door < form_doors; door++) {
        MnSlChrTagData *tag = stc_css_data->tags[door].tag_data;
        if (FormDoorOpen(door) && !tag->use_tag
            && (FormDoorLocked(door) || !Settings_Get(TM_SETTING_DOOR_ZELDA, door)))
            Text_SetText(tag->name, 0, CSS_GetFighterName(CKIND_SHEIK));
    }
    // A team select port with no controller has no hand, and no Z to press.
    int hinted = 0;
    for (int port = 0; port < 4; port++) {
        if (!solo && stc_css_cursors[port]->state == SLCHRCUR_HIDDEN)
            continue;
        int door = FormPortTarget(port, solo);
        if (door >= 0)
            hinted |= 1 << door;
    }
    for (int door = 0; door < form_doors; door++)
        FormHint_Update(door, hinted >> door & 1);
}
static void FormToggle_Start(EventDesc *desc) {
    int solo = *stc_css_maxply == 1;
    form_doors = !solo ? 4 : desc->CSSType == SLCHRKIND_TRAINING ? 2 : 1;
    form_cpu_locked = solo && !Events_CpuFormFree(desc);
    for (form_icon = 0; form_icon < CSS_ICON_COUNT; form_icon++)
        if (stc_css_data->icons[form_icon].c_kind == CKIND_ZELDA)
            break;
    for (int door = 0; door < form_doors; door++) {
        Text *hint = Text_CreateText(0, 0); // The CSS's own canvas, like its names.
        hint->kerning = 1;
        hint->align = 1;
        hint->use_aspect = 1;
        hint->viewport_scale.X = FORM_HINT_SCALE;
        hint->viewport_scale.Y = FORM_HINT_SCALE;
        hint->hidden = 1;
        Text_AddSubtext(hint, 0, 0, "");
        form_hints[door] = hint;
        form_hint_zelda[door] = -1;
    }
    GObj_AddProc(GObj_Create(4, 5, 0), FormToggle_Think, 2); // After the CSS's own input.
}

int Settings_EventCharacters(unsigned step) {
    if (step == TM_CHARACTERS_NOTE_FORMS) { Savestate_NoteForms(); return 0; }
    if (step == TM_CHARACTERS_KEEP_FORMS) { Savestate_KeepForms(); return 0; }
    unsigned page = Settings_Get(TM_SETTING_EVENT_PAGE, 0);
    unsigned event = stc_memcard->EventBackup.event;
    if (page >= sizeof(EventPages) / sizeof(EventPages[0]) || event >= (unsigned)EventPages[page]->eventNum) return 0;
    EventDesc *desc = GetEventDesc(page, event);
    int team_select = desc->CSSType == SLCHRKIND_VS;
    switch (step) {
    case TM_CHARACTERS_OPEN:
        if (team_select) Settings_OpenTeamSelect(desc == &CoopPassing ? 2 : 1);
        break;
    case TM_CHARACTERS_CSS_LOADED:
        FormToggle_Start(desc);
        break;
    case TM_CHARACTERS_CPU: // Legacy events, which come here only for Zelda's icon.
        return Events_CpuFormFree(desc) ? Settings_DoorCharacter(1, CKIND_ZELDA) : CKIND_SHEIK;
    case TM_CHARACTERS_SAVE:
        Settings_ApplyDoorForms();
        if (team_select) {
            Settings_SaveTeamSelect();
            break;
        }
        // Fall through.
    default:
        Settings_Characters(step, desc->allowed_characters.hmn, desc->allowed_characters.cpu,
            desc->CSSType == SLCHRKIND_TRAINING && desc->cpuKind == -1, desc->cpuDefault);
        if (step == TM_CHARACTERS_RESTORE) Settings_LoadDoorForms();
    }
    return 0;
}
