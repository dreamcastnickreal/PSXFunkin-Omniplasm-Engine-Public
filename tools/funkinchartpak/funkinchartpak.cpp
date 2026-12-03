/*
 * funkinchartpak by Regan "CuckyDev" Green
 * (extended multi-engine support)
 * Packs Friday Night Funkin' json formatted charts into a binary file for the PSX port
 *
 * Supported chart families (auto-detected):
 *  - Psych Engine legacy / Kade Engine / vanilla FNF (section arrays [ms, lane, len, type?])
 *  - Psych Engine 1.0 ("format": "psych_v1[_convert]", absolute lanes, sectionBeats,
 *    int note types, inline lane<0 events)
 *  - NightmareVision ("keys"/"lanes" fields, {t,d,l[,k]} dict notes, sectionBeats,
 *    timeChanges [{t, b|bpm, n, d}], events [{strumTime, events: [{type, values}]}])
 *  - Base game V-Slice ("version" + "scrollSpeed", notes per difficulty [{t, d[, l, k, p]}],
 *    events [{t, e, v}]) - BPM/timeChanges come from --meta (or --bpm fallback)
 *  - CodenameEngine ("codenameChart": true, strumLines [{position, keyCount, characters,
 *    notes: [{time, id, sLen, type}]}], noteTypes [...], events [{time, name, params}],
 *    meta embedded or --meta) - BPM from meta + "BPM Change" events
 *
 * Usage: funkinchartpak in_json [--diff NAME] [--meta FILE] [--bpm BPM]
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <unordered_set>
#include <set>
#include <cmath>
#include <string>
#include <cstring>

#include "json.hpp"
using json = nlohmann::json;

#define SECTION_FLAG_OPPFOCUS (1ULL << 15) // Focus on opponent
#define SECTION_FLAG_GFFOCUS  (1ULL << 16) // Focus on girlfriend
#define SECTION_FLAG_P1FOCUS   (1ULL << 17) // Focus on player1
#define SECTION_FLAG_P2FOCUS   (1ULL << 18) // Focus on player2
#define SECTION_FLAG_OPP2FOCUS (1ULL << 19) // Focus on opponent2
#define SECTION_FLAG_BPM_MASK 0x7FFF       // 1/24
#define CHART_FORMAT_MAGIC 0x55435631u       // 'UCV1' marker for the new u64-capable format
#define CHART_POS_END UINT64_MAX

struct Section
{
    uint64_t end;
    uint32_t flag = 0;
};

#define NOTE_FLAG_SUSTAIN     (1 << 4) //Note is a sustain note
#define NOTE_FLAG_SUSTAIN_END (1 << 5) //Is either end of sustain
#define NOTE_FLAG_ALT_ANIM    (1 << 6) //Note plays alt animation
#define NOTE_FLAG_MINE        (1 << 7) //Note is a mine
#define NOTE_FLAG_DANGER      (1 << 8) //Note is a danger
#define NOTE_FLAG_STATIC      (1 << 9) //Note is a static
#define NOTE_FLAG_PHANTOM     (1 << 10) //Note is a phantom
#define NOTE_FLAG_POLICE      (1 << 11) //Note is a police
#define NOTE_FLAG_MAGIC       (1 << 12) //Note is a magic
#define NOTE_FLAG_HIT         (1 << 13) //Note has been hit
#define NOTE_FLAG_SLAM        (1 << 14) //Note is a slam
#define NOTE_FLAG_HALF        (1 << 15) //Note is a half slam
#define NOTE_FLAG_ASBUD       (1 << 16) //Note makes all characters (lg, w4r, y0sh) sing together
#define NOTE_FLAG_YOSHI       (1 << 17) //Note makes y0sh sing solo
#define NOTE_FLAG_GFSING      (1 << 18) //Note makes w4r sing solo, also works with mmgf
#define NOTE_FLAG_GFDUO       (1 << 19) //Note makes gf duet sing with player/opponent
#define NOTE_FLAG_NOANIM      (1 << 20) //Note doesn't play sing animation
#define NOTE_FLAG_ALTCHART    (1u << 31) //Display-only note from an alternate chart
#define NOTE_FLAG_ALT_BG      (1u << 30) //Alternate note renders in background
#define NOTE_FLAG_ALT_OPP2    (1u << 29) //Alternate note animates opponent2
#define NOTE_FLAG_ALT_P2      (1u << 28) //Alternate note animates player2

struct Note
{
    uint64_t pos; // 1/12 steps
    uint32_t type;
    uint16_t is_opponent;
};

// Shared packed-chart events
#define EVENTS_FLAG_VARIANT 0x001FFFFC
#define EVENTS_FLAG_SPEED (1 << 2)
#define EVENTS_FLAG_GF (1 << 3)
#define EVENTS_FLAG_CAMZOOM (1 << 4)
#define EVENTS_FLAG_SETZOOM (1 << 5)
#define EVENTS_FLAG_ZOOMIN (1 << 6)
#define EVENTS_FLAG_LYRICS (1 << 7)
#define EVENTS_FLAG_MULTSV (1 << 8)
#define EVENTS_FLAG_MAXIMA (1 << 9)
#define EVENTS_FLAG_SHAKE (1 << 10)
#define EVENTS_FLAG_TRIGGER (1 << 11)
#define EVENTS_FLAG_PLAYANIM (1 << 12)
#define EVENTS_FLAG_CHAR (1 << 13)
#define EVENTS_FLAG_STAGE (1 << 14)
#define EVENTS_FLAG_SUBTITLE (1 << 15)
#define EVENTS_FLAG_CAMZOOMCHAIN (1 << 16)
#define EVENTS_FLAG_SHAKECHAIN (1 << 17)
#define EVENTS_FLAG_SHOWSONG (1 << 18)
#define EVENTS_FLAG_HIDEHUD (1 << 19)
#define EVENTS_FLAG_PLAYED (1 << 31)

typedef int32_t fixed_t;
#define FIXED_SHIFT (10)
#define FIXED_UNIT (1 << FIXED_SHIFT)

uint64_t PosRound(double pos, double crochet);

struct Event
{
    uint64_t pos = 0;    // 1/12 steps
    uint64_t event = 0;  // flags/variant
    uint64_t value1 = 0; // fixed 22.10
    uint64_t value2 = 0; // fixed 22.10
    // String payloads (PLAYANIM name, CHAR name, STAGE name, SUBTITLE/LYRICS
    // text). The matching value field is rewritten to the blob offset at
    // write time; src/stage.c converts those offsets back to pointers.
    std::string str1;
    std::string str2;
    bool has_str1 = false;
    bool has_str2 = false;
};

// Camera focus segment: from step on, focus target has focus.
struct FocusSeg
{
    double step = 0.0;
    uint8_t focus = 0; // 0 = BF/player, 1 = Dad/opponent, 2 = GF, 3 = player1, 4 = player2, 5 = opponent2
    FocusSeg() {}
    FocusSeg(double step_, uint8_t focus_) : step(step_), focus(focus_) {}
};

struct TimingSegment
{
    double milli_base;
    uint64_t step_base;
    double step_crochet;

    TimingSegment(double milli, uint64_t step, double crochet)
        : milli_base(milli), step_base(step), step_crochet(crochet)
    {
    }
};

// Unified BPM timeline (ms <-> steps) used by every non-trivial timing
// source: legacy changeBPM chains, NMV/VSlice timeChanges, CNE BPM events.
struct BpmSeg
{
    double ms = 0.0;
    double step = 0.0; // absolute steps (1 step = 1/16 note)
    double bpm = 100.0;
    double stepsPerBeat = 4.0;
    double beatsPerMeasure = 4.0;
    BpmSeg() {}
    BpmSeg(double ms_, double step_, double bpm_, double spb_, double bpm_m_)
        : ms(ms_), step(step_), bpm(bpm_), stepsPerBeat(spb_), beatsPerMeasure(bpm_m_) {}
};

struct Timeline
{
    std::vector<BpmSeg> segs;

    double StepCrochetMs(const BpmSeg &sg) const
    {
        return (60000.0 / sg.bpm) / sg.stepsPerBeat;
    }
    const BpmSeg &SegAtMs(double ms) const
    {
        const BpmSeg *best = &segs.front();
        for (const BpmSeg &sg : segs)
        {
            if (sg.ms > ms)
                break;
            best = &sg;
        }
        return *best;
    }
    const BpmSeg &SegAtStep(double step) const
    {
        const BpmSeg *best = &segs.front();
        for (const BpmSeg &sg : segs)
        {
            if (sg.step > step)
                break;
            best = &sg;
        }
        return *best;
    }
    // Absolute steps (float) for a song time in ms.
    double StepOfMs(double ms) const
    {
        const BpmSeg &sg = SegAtMs(ms);
        return sg.step + (ms - sg.ms) / StepCrochetMs(sg);
    }
    // Song time in ms for absolute steps.
    double MsOfStep(double step) const
    {
        const BpmSeg &sg = SegAtStep(step);
        return sg.ms + (step - sg.step) * StepCrochetMs(sg);
    }
    double BpmAtMs(double ms) const { return SegAtMs(ms).bpm; }
    double BpmAtStep(double step) const { return SegAtStep(step).bpm; }
    double StepsPerBeatAtMs(double ms) const { return SegAtMs(ms).stepsPerBeat; }
    double BeatsPerMeasureAtStep(double step) const { return SegAtStep(step).beatsPerMeasure; }
};

static uint32_t BpmFlag(double bpm)
{
    return PosRound(bpm, 1.0 / 24.0) & SECTION_FLAG_BPM_MASK;
}

static std::string JsonString(const json& value)
{
    if (value.is_string())
        return value.get<std::string>();
    if (value.is_number_float())
        return std::to_string(value.get<double>());
    if (value.is_number_integer())
        return std::to_string(value.get<int>());
    if (value.is_number_unsigned())
        return std::to_string(value.get<unsigned int>());
    if (value.is_boolean())
        return value.get<bool>() ? "true" : "false";
    return "";
}

static double JsonDouble(const json &value, double def)
{
    if (value.is_number())
        return value.get<double>();
    if (value.is_string())
    {
        try { return std::stod(value.get<std::string>()); } catch (...) {}
    }
    return def;
}

static std::string TrimString(std::string value)
{
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r' || value.back() == '\n'))
        value.pop_back();
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' || value.front() == '\r' || value.front() == '\n'))
        value.erase(value.begin());
    return value;
}

static std::string LowerString(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), ::tolower);
    return TrimString(value);
}

// Psych 0.1-0.3 numeric note types (Note.defaultNoteTypes)
static const char *PSYCH_INT_TYPES[] = {
    "", "Alt Animation", "Hey!", "Hurt Note", "GF Sing", "No Animation"
};

// Map any engine's note-kind string to our NOTE_FLAG_* bits.
// Returns 0 for normal notes. Unknown kinds warn once (warned set).
static uint32_t MapNoteKind(const std::string &kind, std::set<std::string> &warned)
{
    std::string name = LowerString(kind);
    if (name.empty() || name == "normal" || name == "none")
        return 0;
    if (name == "alt animation" || name == "alt anim note" || name == "alt anim" || name == "mom")
        return NOTE_FLAG_ALT_ANIM;
    if (name == "hurt note" || name == "hurt" || name == "mine")
        return NOTE_FLAG_MINE;
    if (name == "hd note" || name == "hd")
        return NOTE_FLAG_DANGER;
    if (name == "static note" || name == "static")
        return NOTE_FLAG_STATIC;
    if (name == "phantom note" || name == "phantom")
        return NOTE_FLAG_PHANTOM;
    if (name == "police")
        return NOTE_FLAG_POLICE;
    if (name == "magic")
        return NOTE_FLAG_MAGIC;
    if (name == "half slam lane 1" || name == "half slam lane 2" || name == "half slam lane 3" || name == "half slam")
        return NOTE_FLAG_HALF;
    if (name == "normal slam" || name == "slam")
        return NOTE_FLAG_SLAM;
    if (name == "as bud note" || name == "asbud")
        return NOTE_FLAG_ASBUD;
    if (name == "yoshi note" || name == "yoshi")
        return NOTE_FLAG_YOSHI;
    if (name == "gf sing")
        return NOTE_FLAG_GFSING;
    if (name == "gf duet")
        return NOTE_FLAG_GFDUO;
    if (name == "no animation" || name == "no anim note" || name == "no anim")
        return NOTE_FLAG_NOANIM;
    if (name == "hey!")
        return 0; // no hey anim on PSX; plain sing is the least wrong
    if (name == "fx")
        return 0;
    if (warned.insert(kind).second)
        std::cout << "warning: unknown note kind '" << kind << "' packed as normal" << '\n';
    return 0;
}

static uint32_t MapNoteKindJson(const json &kind, std::set<std::string> &warned)
{
    if (kind.is_number_integer() || kind.is_number_unsigned())
    {
        long idx = kind.get<long>();
        std::string name = "";
        if (idx >= 0 && idx < (long)(sizeof(PSYCH_INT_TYPES) / sizeof(PSYCH_INT_TYPES[0])))
            name = PSYCH_INT_TYPES[idx];
        else if (warned.insert("intkind:" + std::to_string(idx)).second)
            std::cout << "warning: unknown numeric note type " << idx << " packed as normal" << '\n';
        return MapNoteKind(name, warned);
    }
    if (kind.is_string())
        return MapNoteKind(kind.get<std::string>(), warned);
    return 0;
}

static std::string CanonicalEventName(const std::string &name)
{
    std::string key = LowerString(name);
    if (key == "focuscamera" || key == "camera movement" || key == "move camera")
        return "Move Camera";
    if (key == "playanimation" || key == "play animation" || key == "character animation")
        return "Play Animation";
    if (key == "zoomcamera" || key == "zoom camera" || key == "camera zoom" || key == "set zoom")
        return "Set Zoom";
    if (key == "add camera zoom")
        return "Add Camera Zoom";
    if (key == "change scroll speed")
        return "Change Scroll Speed";
    if (key == "set gf speed")
        return "Set GF Speed";
    if (key == "lyrics")
        return "Lyrics";
    if (key == "mult sv")
        return "Mult SV";
    if (key == "maxima")
        return "maxima";
    if (key == "screen shake")
        return "Screen Shake";
    if (key == "triggers universal" || key == "universal event" || key == "all stars trigger")
        return "Triggers Universal";
    if (key == "change character" || key == "character change")
        return "Change Character";
    if (key == "change stage" || key == "stage change")
        return "Change Stage";
    if (key == "add subtitle")
        return "Add Subtitle";
    if (key == "camera zoom chain")
        return "Camera Zoom Chain";
    if (key == "screen shake chain")
        return "Screen Shake Chain";
    if (key == "show song")
        return "Show Song";
    if (key == "ocultar hud" || key == "hide hud")
        return "Hide HUD";
    if (key == "zoomin")
        return "zoomin";
    return name;
}

// Our PLAYANIM target: 0 = player/bf, 1 = opponent/dad, 2 = gf.
// Psych default (absent/0) = dad.
static uint32_t MapPlayAnimTarget(const std::string &raw)
{
    std::string s = LowerString(raw);
    if (s == "bf" || s == "boyfriend" || s == "player" || s == "1")
        return 0;
    if (s == "gf" || s == "girlfriend" || s == "2")
        return 2;
    return 1; // "dad", "opponent", "0", "" and anything else
}

// Camera focus IDs: 0 = BF/player, 1 = Dad/opponent, 2 = GF, 3 = player1, 4 = player2, 5 = opponent2.
// Shared by V-Slice, CNE, and NMV camera events.
static uint8_t CameraFocusWord(const std::string &raw)
{
    std::string s = LowerString(raw);
    if (s == "gf" || s == "girlfriend" || s == "gchar" || s == "2")
        return 2;
    if (s == "bf" || s == "boyfriend" || s == "player" || s == "pchar" || s == "3")
        return 3;
    if (s == "player2" || s == "pchar2" || s == "p2" || s == "4")
        return 4;
    if (s == "opponent2" || s == "ochar2" || s == "5")
        return 5;
    if (s == "dad" || s == "opponent" || s == "ochar" || s == "0")
        return 1;
    return 0; // "bf", "boyfriend", "player", "1" and anything else
}

static uint64_t EventPosFromMilli(double milli, const std::vector<TimingSegment>& timing)
{
    const TimingSegment *segment = &timing.front();
    for (const TimingSegment& candidate : timing)
    {
        if (candidate.milli_base > milli)
            break;
        segment = &candidate;
    }

    return (segment->step_base * 12) + PosRound((milli - segment->milli_base) * 12.0, segment->step_crochet);
}

void Events_Read(json& i, Event& event_src, std::vector<Event>& event_target,
                 std::vector<FocusSeg>* segs = nullptr, uint64_t event_pos = 0)
{
    std::string event_name = CanonicalEventName(JsonString(i[0]));
    std::string value1 = JsonString(i[1]);
    std::string value2 = JsonString(i[2]);

    if (event_name == "" && value1 == "zoomin")
    {
        event_name = value1;
        value1 = value2;
        value2 = "";
    }

    if (event_name == "Change Scroll Speed")
		event_src.event |= EVENTS_FLAG_SPEED;

	if (event_name == "Set GF Speed")
		event_src.event |= EVENTS_FLAG_GF;

	if (event_name == "Add Camera Zoom")
		event_src.event |= EVENTS_FLAG_CAMZOOM;

	if (event_name == "Set Zoom" || event_name == "Zoom Camera")
		event_src.event |= EVENTS_FLAG_SETZOOM;

	if (event_name == "zoomin")
		event_src.event |= EVENTS_FLAG_ZOOMIN;

	if (event_name == "Lyrics")
		event_src.event |= EVENTS_FLAG_LYRICS;

	if (event_name == "Mult SV")
		event_src.event |= EVENTS_FLAG_MULTSV;

	if (event_name == "maxima")
		event_src.event |= EVENTS_FLAG_MAXIMA;

	if (event_name == "Screen Shake")
		event_src.event |= EVENTS_FLAG_SHAKE;

	if (event_name == "Triggers Universal" || event_name == "Universal Event" || event_name == "All Stars Trigger")
		event_src.event |= EVENTS_FLAG_TRIGGER;

	if (event_name == "Play Animation" || event_name == "Character Animation")
		event_src.event |= EVENTS_FLAG_PLAYANIM;

	if (event_name == "Change Character" || event_name == "Character Change")
		event_src.event |= EVENTS_FLAG_CHAR;

	if (event_name == "Change Stage" || event_name == "Stage Change")
		event_src.event |= EVENTS_FLAG_STAGE;

	if (event_name == "Add Subtitle")
		event_src.event |= EVENTS_FLAG_SUBTITLE;

	if (event_name == "Camera Zoom Chain")
		event_src.event |= EVENTS_FLAG_CAMZOOMCHAIN;

	if (event_name == "Screen Shake Chain")
		event_src.event |= EVENTS_FLAG_SHAKECHAIN;

	if (event_name == "Show Song")
		event_src.event |= EVENTS_FLAG_SHOWSONG;

	if (event_name == "Ocultar HUD" || event_name == "Hide HUD")
		event_src.event |= EVENTS_FLAG_HIDEHUD;

    // Move Camera: record focus segment if segs vector provided
    if (event_name == "Move Camera" && segs)
    {
        segs->push_back(FocusSeg((double)event_pos / 12.0, CameraFocusWord(value1)));
        std::cout << "Found event!: Move Camera " << value1 << " (section focus)" << '\n';
    }

	if (event_src.event & EVENTS_FLAG_VARIANT)
	{
		// Check if Change speed event flag is set
		if (event_src.event & EVENTS_FLAG_SPEED)
		{
			// Set default values for the first and second values if they are empty strings
		    value1 = (value1 == "") ? "1" : value1;
		    value2 = (value2 == "") ? "0" : value2;
		}

		// Check if GF event flag is set
		if (event_src.event & EVENTS_FLAG_GF)
		{
		    // Set default values for the first and second values if they are empty strings
		    value1 = (value1 == "") ? "1" : value1;
		    value2 = (value2 == "") ? "0" : value2;
		}

		// Check if CAMZOOM event flag is set
		if (event_src.event & EVENTS_FLAG_CAMZOOM)
		{
		    // Set default values for the first and second values if they are empty strings
		    value1 = (value1 == "") ? "0.015" : value1; // cam zoom
		    value2 = (value2 == "") ? "0.03" : value2; // hud zoom
		}

		if (event_src.event & EVENTS_FLAG_SETZOOM)
		{
		    value1 = (value1 == "") ? "1" : value1;
		    value2 = "0";
		}

		if (event_src.event & EVENTS_FLAG_ZOOMIN)
		{
		    value1 = (value1 == "") ? "0" : value1;
		    value2 = "0";
		}

		if (event_src.event & EVENTS_FLAG_PLAYANIM)
		{
			// value1 = animation name (string payload), value2 = character
			// target (0 = player/bf, 1 = opponent/dad, 2 = gf).
			event_src.has_str1 = true;
			event_src.str1 = value1;
			try {
				event_src.value2 = MapPlayAnimTarget(value2);
			} catch (...) {
				event_src.value2 = 1;
			}
			event_src.value1 = 0;
			std::cout << "Found event!: " << event_name << " \"" << value1 << "\" " << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_CHAR)
		{
			// Change Character: value1 = character slot, value2 = character
			// name (string payload; engine also accepts small numeric IDs).
			try {
				event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
			} catch (...) {
				event_src.value1 = 0;
			}
			event_src.has_str2 = true;
			event_src.str2 = value2;
			event_src.value2 = 0;
			std::cout << "Found event!: " << event_name << " " << value1 << "," << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_STAGE)
		{
			// Change Stage: value1 = StageId (small int, kept numeric) or
			// stage background name (string payload).
			bool numeric = !value1.empty() && value1.find_first_not_of("0123456789") == std::string::npos;
			if (numeric)
			{
				try {
					event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
				} catch (...) {
					event_src.value1 = 0;
				}
			}
			else
			{
				event_src.has_str1 = true;
				event_src.str1 = value1;
				event_src.value1 = 0;
			}
			try {
				event_src.value2 = static_cast<uint32_t>(std::stoul(value2));
			} catch (...) {
				event_src.value2 = 0;
			}
			std::cout << "Found event!: " << event_name << " " << value1 << "," << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_LYRICS)
		{
			std::string lyric = value1;
			std::string color = "WHITE";
                        uint32_t font_id = 0;
                        uint32_t custom_color_hex = 0;
			size_t token_pos;
			while ((token_pos = lyric.rfind("--")) != std::string::npos)
			{
				std::string token = TrimString(lyric.substr(token_pos + 2));
				lyric = TrimString(lyric.substr(0, token_pos));
				if (token == "WHITE" || token == "RED" || token == "ORANGE" ||
                                    token == "BLUE" || token == "YELLOW" || token == "GREEN" ||
                                    token == "BROWN" || token == "BLACK" || token == "PURPLE")
					color = token;
				else if (token == "CDR")
					font_id = 0;
				else if (token == "BOLD")
					font_id = 1;
				else if (token == "ARIAL")
					font_id = 2;
				else if (token.size() == 6 || token.size() == 8)
				{
					bool is_hex = true;
					for (char c : token)
						if (!isxdigit(c)) { is_hex = false; break; }
					if (is_hex)
					{
						color = "CUSTOM";
						custom_color_hex = std::stoul(token, nullptr, 16);
						if (token.size() == 8)
							custom_color_hex &= 0xFFFFFF;
					}
				}
			}

			event_src.has_str1 = true;
			event_src.str1 = lyric;
			event_src.value1 = 0;

			if (color == "CUSTOM")
			{
				uint32_t r = (custom_color_hex >> 16) & 0xFF;
				uint32_t g = (custom_color_hex >> 8) & 0xFF;
				uint32_t b = custom_color_hex & 0xFF;
				r = (r * 128) / 255;
				g = (g * 128) / 255;
				b = (b * 128) / 255;
				event_src.value2 = 0xFF000000 | (r << 16) | (g << 8) | b;
			}
			else
			{
				uint32_t color_id = 0;
				if (color == "RED")    color_id = 1;
				else if (color == "ORANGE") color_id = 2;
				else if (color == "BLUE")   color_id = 3;
				else if (color == "YELLOW")  color_id = 4;
				else if (color == "GREEN")  color_id = 5;
				else if (color == "BROWN")  color_id = 6;
				else if (color == "BLACK")  color_id = 7;
				else if (color == "PURPLE") color_id = 8;
				else if (color == "WHITE")  color_id = 9;

				uint32_t scale_id = 0;
				if (value2 != "")
					scale_id = static_cast<uint32_t>(std::stoi(value2) + 1);

				event_src.value2 = color_id | (scale_id << 8) | (font_id << 16);
			}
			std::cout << "Found event!: " << event_name << " " << lyric << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_MULTSV)
		{
			// value1: 0=stop, 1=resume (raw integer, no FIXED_UNIT)
			try {
				event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
			} catch (...) {
				event_src.value1 = 0;
			}
			event_src.value2 = 0;
			std::cout << "Found event!: " << event_name << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_MAXIMA)
		{
			uint32_t action = 1; // default rise
			if (value1 == "listen") action = 2;
			else if (value1 == "go") action = 3;
			else if (value1 == "one") action = 4;
			else if (value1 == "more") action = 5;
			else if (value1 == "set") action = 6;
			else if (value1 == "ultimate") action = 7;
			event_src.value1 = action;
			event_src.value2 = 0;
			std::cout << "Found event!: " << event_name << " " << value1 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_SHAKE)
		{
			// value1 = "duration_sec,intensity" for game camera
			// value2 = same for HUD camera
			auto parseShake = [](const std::string &val) -> uint32_t {
				if (val.empty()) return 0;
				auto comma = val.find(',');
				if (comma == std::string::npos) return 0;
				double duration = std::stod(val.substr(0, comma));
				double intensity = std::stod(val.substr(comma + 1));
				uint32_t frames = static_cast<uint32_t>(duration * 60.0 + 0.5);
				if (frames < 1 && duration > 0.0) frames = 1;
				if (frames > 0xFFFF) frames = 0xFFFF;
				uint32_t intensity_fixed = static_cast<uint32_t>(intensity * FIXED_UNIT);
				if (intensity_fixed > 0xFFFF) intensity_fixed = 0xFFFF;
				return (frames << 16) | intensity_fixed;
			};
			event_src.value1 = parseShake(value1);
			event_src.value2 = parseShake(value2);
			std::cout << "Found event!: " << event_name << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_TRIGGER)
		{
			// Universal Event Trigger (All Stars)
			// value1: act switch (0-4), value2: trigger value
			try {
				event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
			} catch (...) {
				event_src.value1 = 0;
			}
			try {
				event_src.value2 = static_cast<uint32_t>(std::stoul(value2));
			} catch (...) {
				event_src.value2 = 0;
			}
			std::cout << "Found event!: " << event_name << " " << value1 << "," << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_SUBTITLE)
		{
			// Add Subtitle Event - similar to lyrics but with color support
			std::string subtitle_text = value1;
			std::string color_hex = value2;

			event_src.has_str1 = true;
			event_src.str1 = subtitle_text;
			event_src.value1 = 0; // subtitle text stored separately

			// Parse hex color (0xFFRRGGBB format)
			if (!color_hex.empty() && color_hex.size() >= 8 && color_hex.substr(0, 2) == "0x")
			{
				try {
					uint32_t hex_color = std::stoul(color_hex, nullptr, 16);
					uint32_t r = (hex_color >> 16) & 0xFF;
					uint32_t g = (hex_color >> 8) & 0xFF;
					uint32_t b = hex_color & 0xFF;
					// Convert to 0-128 range for PSX
					r = (r * 128) / 255;
					g = (g * 128) / 255;
					b = (b * 128) / 255;
					event_src.value2 = 0xFF000000 | (r << 16) | (g << 8) | b;
				} catch (...) {
					event_src.value2 = 0xFF808080; // Default gray
				}
			}
			else
			{
				event_src.value2 = 0xFF808080; // Default gray
			}

			std::cout << "Found event!: " << event_name << " \"" << subtitle_text << "\" " << color_hex << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_CAMZOOMCHAIN)
		{
			// Camera Zoom Chain Event
			// value1: "intensity1, intensity2" for camera and hud zoom
			// value2: "count, interval" for number of zooms and timing
			auto parseZoomChain = [](const std::string &val) -> uint32_t {
				if (val.empty()) return 0;
				auto comma = val.find(',');
				if (comma == std::string::npos) return 0;
				double val1 = std::stod(val.substr(0, comma));
				double val2 = std::stod(val.substr(comma + 1));
				uint32_t param1 = static_cast<uint32_t>(val1 * FIXED_UNIT);
				uint32_t param2 = static_cast<uint32_t>(val2 * FIXED_UNIT);
				if (param1 > 0xFFFF) param1 = 0xFFFF;
				if (param2 > 0xFFFF) param2 = 0xFFFF;
				return (param1 << 16) | param2;
			};
			event_src.value1 = parseZoomChain(value1);
			event_src.value2 = parseZoomChain(value2);
			std::cout << "Found event!: " << event_name << " " << value1 << "," << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_SHAKECHAIN)
		{
			// Screen Shake Chain Event
			// value1: "duration_sec,intensity" for game camera chain
			// value2: "count,interval_sec" for number of shakes and timing
			auto parseShakeChain = [](const std::string &val) -> uint32_t {
				if (val.empty()) return 0;
				auto comma = val.find(',');
				if (comma == std::string::npos) return 0;
				double val1 = std::stod(val.substr(0, comma));
				double val2 = std::stod(val.substr(comma + 1));
				uint32_t param1, param2;

				// For duration,intensity format
				if (val1 < 10.0) { // Likely duration in seconds
					param1 = static_cast<uint32_t>(val1 * 60.0 + 0.5); // Convert to frames
					param2 = static_cast<uint32_t>(val2 * FIXED_UNIT); // Intensity
				} else { // For count,interval format
					param1 = static_cast<uint32_t>(val1); // Count
					param2 = static_cast<uint32_t>(val2 * 60.0 + 0.5); // Interval in frames
				}

				if (param1 > 0xFFFF) param1 = 0xFFFF;
				if (param2 > 0xFFFF) param2 = 0xFFFF;
				return (param1 << 16) | param2;
			};
			event_src.value1 = parseShakeChain(value1);
			event_src.value2 = parseShakeChain(value2);
			std::cout << "Found event!: " << event_name << " " << value1 << "," << value2 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_SHOWSONG)
		{
			// Show Song Event
			// value1: show/hide flag (0=hide, 1=show)
			try {
				event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
			} catch (...) {
				event_src.value1 = 0;
			}
			event_src.value2 = 0;
			std::cout << "Found event!: " << event_name << " " << value1 << '\n';
			event_target.push_back(event_src);
			return;
		}

		if (event_src.event & EVENTS_FLAG_HIDEHUD)
		{
			// Hide HUD Event (Ocultar HUD)
			// value1: hide/show flag (0=show, 1=hide)
			try {
				event_src.value1 = static_cast<uint32_t>(std::stoul(value1));
			} catch (...) {
				event_src.value1 = 0;
			}
			event_src.value2 = 0;
			std::cout << "Found event!: " << event_name << " " << value1 << '\n';
			event_target.push_back(event_src);
			return;
		}

		//fixed values by 1024
		try {
			event_src.value1 = static_cast<uint32_t>(std::stof(value1) * FIXED_UNIT);
		} catch (...) {
			event_src.value1 = 0;
		}
		try {
			event_src.value2 = static_cast<uint32_t>(std::stof(value2) * FIXED_UNIT);
		} catch (...) {
			event_src.value2 = 0;
		}
		std::cout << "Found event!: " << event_name << '\n';

		event_target.push_back(event_src);
	}
}

static bool AppendSharedEvent(const std::string &name, const std::string &value1,
                              const std::string &value2, uint64_t pos,
                              std::vector<Event> &events, std::vector<FocusSeg> &segs)
{
    std::string canonical = CanonicalEventName(name);
    if (canonical == "Song Event" || canonical == "BPM Change" ||
        canonical == "Time Signature Change")
        return true;

    json triple = json::array({canonical, value1, value2});
    Event event;
    size_t event_count = events.size();
    size_t focus_count = segs.size();
    Events_Read(triple, event, events, &segs, pos);
    return events.size() != event_count || segs.size() != focus_count;
}

uint16_t ChartKey(json &j)
{
    // Manual key count override
    if (j.contains("keys") && j["keys"].is_number_integer())
        return j["keys"].get<uint16_t>();

    // Shaggy keys preset
    switch (j.value("mania", 0))
    {
    case 0:
        return 4;
    case 1:
        return 6;
    case 2:
        return 7;
    case 3:
        return 9;
    case 4:
        return 5;
    }

    // FNF original keys
    return 4;
}

// Count the key count from raw note lanes (works for every section-based
// family: legacy arrays, {t,d,l} dicts). Psych-family charts store both
// sides in one lane space, so keys = lane count / 2.
static uint16_t KeysFromLanes(const json &sections, uint16_t fallback)
{
    long maxlane = -1;
    if (!sections.is_array())
        return fallback;
    for (auto &sec : sections)
    {
        if (!sec.is_object())
            continue;
        auto it = sec.find("sectionNotes");
        if (it == sec.end() || !it->is_array())
            continue;
        for (auto &n : *it)
        {
            long lane = -1;
            if (n.is_object())
            {
                auto d = n.find("d");
                if (d != n.end() && d->is_number_integer())
                    lane = d->get<long>();
            }
            else if (n.is_array() && n.size() > 1 && n[1].is_number_integer())
            {
                lane = n[1].get<long>();
            }
            if (lane > maxlane)
                maxlane = lane;
        }
    }
    if (maxlane < 0)
        return fallback;
    long lanes = maxlane + 1;
    if ((lanes % 2 == 0) && (lanes / 2 == 4 || lanes / 2 == 5 || lanes / 2 == 6 || lanes / 2 == 7 || lanes / 2 == 9))
        return (uint16_t)(lanes / 2);
    return fallback;
}

uint64_t PosRound(double pos, double crochet)
{
    return static_cast<uint64_t>(std::floor(pos / crochet + 0.5));
}

void WriteWord(std::ostream &out, uint16_t word)
{
    out.put(word >> 0);
    out.put(word >> 8);
}

void WriteDWord(std::ostream &out, uint32_t dword)
{
    out.put(static_cast<char>(dword >> 0));
    out.put(static_cast<char>(dword >> 8));
    out.put(static_cast<char>(dword >> 16));
    out.put(static_cast<char>(dword >> 24));
}

void WriteQWord(std::ostream &out, uint64_t qword)
{
    out.put(static_cast<char>(qword >> 0));
    out.put(static_cast<char>(qword >> 8));
    out.put(static_cast<char>(qword >> 16));
    out.put(static_cast<char>(qword >> 24));
    out.put(static_cast<char>(qword >> 32));
    out.put(static_cast<char>(qword >> 40));
    out.put(static_cast<char>(qword >> 48));
    out.put(static_cast<char>(qword >> 56));
}

// Parsed note in absolute engine terms (shared by every chart family).
struct ParsedNote
{
    double ms = 0.0;      // song time in ms
    int lane = 0;         // absolute lane: 0..keys-1 player, keys..2*keys-1 opponent
    double len_ms = 0.0;  // sustain length in ms
    uint32_t flags = 0;   // NOTE_FLAG_* bits (lane excluded)
    bool is_opponent = false;
};

// Emit a head note plus `extras` sustain segments (each 12 substeps).
static void EmitSustains(std::vector<Note> &notes, uint64_t pos_sub, uint32_t lane_flags,
                         uint32_t lane, uint16_t is_opp, uint64_t extras, int &score)
{
    Note head;
    head.pos = pos_sub;
    head.type = lane_flags | (extras > 0 ? NOTE_FLAG_SUSTAIN_END : 0);
    head.is_opponent = is_opp;
    (void)lane;
    notes.push_back(head);
    if (!is_opp && !(lane_flags & (NOTE_FLAG_SUSTAIN | NOTE_FLAG_MINE | NOTE_FLAG_DANGER |
                                   NOTE_FLAG_STATIC | NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE |
                                   NOTE_FLAG_MAGIC | NOTE_FLAG_ALTCHART)))
        score += 350;
    for (uint64_t k = 0; k < extras; k++)
    {
        Note sus;
        sus.pos = pos_sub + ((k + 1) * 12);
        sus.type = lane_flags | NOTE_FLAG_SUSTAIN;
        if (k == extras - 1)
            sus.type |= NOTE_FLAG_SUSTAIN_END;
        else
            sus.type &= ~NOTE_FLAG_SUSTAIN_END;
        sus.is_opponent = is_opp;
        notes.push_back(sus);
    }
}

static int PackChart(json &j, json &meta, bool has_meta, const std::string &in_path,
                     const std::string &diff_arg, double bpm_fallback,
                     const std::string &sides_arg, const std::string &alt_path,
                     const std::string &alt_mode, const std::string &alt_side);

int main(int argc, char *argv[])
{
    std::string diff_arg = "";
    std::string meta_path = "";
    std::string sides_arg = "auto";
    std::string alt_path = "";
    std::string alt_mode = "bg";
    std::string alt_side = "opponent";
    double bpm_fallback = 0.0;

    std::string in_path = "";
    for (int a = 1; a < argc; a++)
    {
        std::string arg = argv[a];
        if ((arg == "--diff" || arg == "--difficulty") && a + 1 < argc)
            diff_arg = argv[++a];
        else if (arg == "--meta" && a + 1 < argc)
            meta_path = argv[++a];
        else if (arg == "--bpm" && a + 1 < argc)
            bpm_fallback = std::stod(argv[++a]);
        else if (arg == "--alt" && a + 1 < argc)
            alt_path = argv[++a];
        else if (arg == "--alt-mode" && a + 1 < argc)
        {
            alt_mode = LowerString(argv[++a]);
            if (alt_mode != "bg" && alt_mode != "hud")
            {
                std::cout << "--alt-mode must be bg or hud" << std::endl;
                return 1;
            }
        }
        else if (arg == "--alt-side" && a + 1 < argc)
        {
            alt_side = LowerString(argv[++a]);
            if (alt_side != "both" && alt_side != "player" &&
                alt_side != "opponent" && alt_side != "none")
            {
                std::cout << "--alt-side must be both, player, opponent or none" << std::endl;
                return 1;
            }
        }
        else if (arg == "--sides" && a + 1 < argc)
        {
            sides_arg = LowerString(argv[++a]);
            if (sides_arg != "absolute" && sides_arg != "relative" && sides_arg != "auto")
            {
                std::cout << "--sides must be absolute, relative or auto" << std::endl;
                return 1;
            }
        }
        else if (in_path.empty())
            in_path = arg;
        else
        {
            std::cout << "unknown argument: " << arg << std::endl;
            return 1;
        }
    }

    if (in_path.empty())
    {
        std::cout << "usage: funkinchartpak in_json [--diff NAME] [--meta FILE] [--bpm BPM] [--sides absolute|relative|auto] [--alt alt-notes.json] [--alt-mode bg|hud] [--alt-side both|player|opponent|none]" << std::endl;
        return 0;
    }

    // Read json
    std::ifstream i(in_path);
    if (!i.is_open())
    {
        std::cout << "Failed to open " << in_path << std::endl;
        return 1;
    }
    json j;
    try
    {
        i >> j;
    }
    catch (std::exception &ex)
    {
        std::cout << "Failed to parse " << in_path << ": " << ex.what() << std::endl;
        return 1;
    }

    json meta;
    bool has_meta = false;
    if (!meta_path.empty())
    {
        std::ifstream m(meta_path);
        if (!m.is_open())
        {
            std::cout << "Failed to open meta " << meta_path << std::endl;
            return 1;
        }
        try
        {
            m >> meta;
            has_meta = true;
        }
        catch (std::exception &ex)
        {
            std::cout << "Failed to parse meta " << meta_path << ": " << ex.what() << std::endl;
            return 1;
        }
    }

    if (alt_path.empty())
    {
        size_t dot = in_path.find_last_of('.');
        std::string auto_alt = (dot == std::string::npos ? in_path : in_path.substr(0, dot)) + "-alt-notes.json";
        std::ifstream probe(auto_alt);
        if (probe.is_open())
        {
            alt_path = auto_alt;
            std::cout << in_path << " auto alternate chart: " << alt_path << std::endl;
        }
    }

    try
    {
        return PackChart(j, meta, has_meta, in_path, diff_arg, bpm_fallback, sides_arg, alt_path, alt_mode, alt_side);
    }
    catch (std::exception &ex)
    {
        std::cout << "error packing " << in_path << ": " << ex.what() << std::endl;
        return 1;
    }
}

// ---------------------------------------------------------------------------
// Chart family detection + per-family parsing into ParsedNote / sections /
// events on one shared BPM Timeline.
// ---------------------------------------------------------------------------

enum ChartFamily
{
    FAM_SECTIONS, // Psych legacy / Kade / Psych 1.0 / NightmareVision sections
    FAM_VSLICE,   // base game ("version" + "scrollSpeed", notes per difficulty)
    FAM_CNE       // CodenameEngine ("codenameChart": true, strumLines)
};

static bool LooksAbsoluteFormat(const json &song)
{
    auto f = song.find("format");
    if (f != song.end() && f->is_string())
    {
        std::string fmt = LowerString(f->get<std::string>());
        if (fmt.find("psych_v1") != std::string::npos || fmt.find("nmv2") != std::string::npos)
            return true;
    }
    return false;
}

// Build a Timeline from NMV/VSlice-style timeChanges [{t, b|bpm, n, d}].
// Returns false when there is nothing usable.
static bool BuildTimelineFromChanges(const json &changes, double initial_bpm, Timeline &tl)
{
    if (!changes.is_array() || changes.empty())
        return false;
    struct Raw { double ms, bpm, spb, bpm_m; };
    std::vector<Raw> raw;
    for (auto &c : changes)
    {
        if (!c.is_object())
            continue;
        double bpm = 0.0;
        auto bb = c.find("bpm");
        if (bb != c.end() && bb->is_number())
            bpm = bb->get<double>();
        else
        {
            auto b2 = c.find("b");
            if (b2 != c.end() && b2->is_number())
                bpm = b2->get<double>();
        }
        if (bpm <= 0.0)
            continue;
        double ms = JsonDouble(c.value("t", json()), 0.0);
        double spb = JsonDouble(c.value("n", json()), 4.0);
        double bpm_m = JsonDouble(c.value("d", json()), 4.0);
        if (spb <= 0.0) spb = 4.0;
        if (bpm_m <= 0.0) bpm_m = 4.0;
        raw.push_back({ms, bpm, spb, bpm_m});
    }
    if (raw.empty())
        return false;
    std::sort(raw.begin(), raw.end(), [](const Raw &a, const Raw &b) { return a.ms < b.ms; });
    tl.segs.clear();
    double step_cursor = 0.0;
    bool first = true;
    for (auto &r : raw)
    {
        if (first && r.ms > 0.0)
        {
            if (initial_bpm <= 0.0)
                return false;
            tl.segs.push_back(BpmSeg(0.0, 0.0, initial_bpm, 4.0, 4.0));
            step_cursor = 0.0;
        }
        if (!first)
        {
            const BpmSeg &prev = tl.segs.back();
            double crochet = (60000.0 / prev.bpm) / prev.stepsPerBeat;
            step_cursor = prev.step + (r.ms - prev.ms) / crochet;
        }
        tl.segs.push_back(BpmSeg(r.ms, step_cursor, r.bpm, r.spb, r.bpm_m));
        first = false;
    }
    return true;
}

// timeChanges may live in the chart, in --meta, or in meta.playData-adjacent
// spots; this collects the first usable array found.
static const json *FindTimeChanges(const json &chart, const json &meta, bool has_meta)
{
    auto c = chart.find("timeChanges");
    if (c != chart.end() && c->is_array() && !c->empty())
        return &(*c);
    if (has_meta)
    {
        auto m = meta.find("timeChanges");
        if (m != meta.end() && m->is_array() && !m->empty())
            return &(*m);
    }
    return nullptr;
}

static std::string PickVSliceDiff(const json &notes, const std::string &diff_arg)
{
    if (!diff_arg.empty() && notes.contains(diff_arg))
        return diff_arg;
    if (notes.contains("normal"))
        return "normal";
    for (auto it = notes.begin(); it != notes.end(); ++it)
        return it.key();
    throw std::runtime_error("VSlice chart has no note difficulties");
}

// Shared .cht writer: sections + notes + events + string blob.
static int WriteChart(const std::string &in_path, double speed, uint16_t keys, uint8_t lanes,
                      std::vector<Section> &sections, std::vector<Note> &notes,
                      std::vector<Event> &events, int score)
{
    std::cout << in_path << " speed: " << speed << " keys: " << keys << std::endl;
    std::cout << "max score: " << score << std::endl;

    // Sort notes
    std::sort(notes.begin(), notes.end(), [](Note a, Note b) {
        if (a.pos == b.pos)
            return (b.type & NOTE_FLAG_SUSTAIN) && !(a.type & NOTE_FLAG_SUSTAIN);
        else
            return a.pos < b.pos;
    });

    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        if (a.pos != b.pos)
            return a.pos < b.pos;
        return a.event < b.event;
    });

    // Side split transparency (heads only, sustains excluded).
    {
        size_t heads_p = 0, heads_o = 0;
        for (auto &n : notes)
        {
            if (n.pos == CHART_POS_END || (n.type & NOTE_FLAG_SUSTAIN))
                continue;
            if (n.is_opponent)
                heads_o++;
            else
                heads_p++;
        }
        std::cout << "side split: player " << heads_p << " / opponent " << heads_o << std::endl;
    }

    // Push dummy section and note
    Section dum_section;
    dum_section.end = CHART_POS_END;
    dum_section.flag = sections[sections.size() - 1].flag;
    sections.push_back(dum_section);

    Note dum_note;
    dum_note.pos = CHART_POS_END;
    dum_note.type = NOTE_FLAG_HIT;
    dum_note.is_opponent = false;
    notes.push_back(dum_note);

    Event dum_event;
    dum_event.pos = CHART_POS_END;
    dum_event.event = EVENTS_FLAG_PLAYED;
    dum_event.value1 = 0;
    dum_event.value2 = 0;
    events.push_back(dum_event);

    // Write to output
    std::ofstream out(std::string(in_path) + ".cht", std::ostream::binary);
    if (!out.is_open())
    {
        std::cout << "Failed to open " << in_path << ".cht" << std::endl;
        return 1;
    }

    // Write headers (u32 speed_fixed, u16 keys, u8 lanes, u32 note offset, u32 magic)
    WriteDWord(out, static_cast<fixed_t>(speed * FIXED_UNIT));
    WriteWord(out, keys);
    out.put(lanes);
    WriteDWord(out, 15 + static_cast<uint32_t>(sections.size()) * 12);
    WriteDWord(out, CHART_FORMAT_MAGIC);

    // Write sections (u64 end, u32 flag)
    for (auto &i : sections)
    {
        WriteQWord(out, i.end);
        WriteDWord(out, i.flag);
    }

    // Write notes (u64 pos, u32 type, u16 is_opponent)
    for (auto &i : notes)
    {
        WriteQWord(out, i.pos);
        WriteDWord(out, i.type);
        WriteWord(out, static_cast<uint16_t>(i.is_opponent ? 1 : 0));
    }

    uint64_t blob_offset = 15 + static_cast<uint64_t>(sections.size()) * 12 +
        static_cast<uint64_t>(notes.size()) * 14 + static_cast<uint64_t>(events.size()) * 32;

    // Write events (u64 pos, u64 event, u64 value1, u64 value2), rewriting
    // string payloads to blob offsets.
    for (auto &e : events)
    {
        uint64_t v1 = e.value1;
        uint64_t v2 = e.value2;
        if (e.has_str1)
        {
            v1 = blob_offset;
            blob_offset += static_cast<uint64_t>(e.str1.size() + 1);
        }
        if (e.has_str2)
        {
            v2 = blob_offset;
            blob_offset += static_cast<uint64_t>(e.str2.size() + 1);
        }
        WriteQWord(out, e.pos);
        WriteQWord(out, e.event);
        WriteQWord(out, v1);
        WriteQWord(out, v2);
    }

    for (auto &e : events)
    {
        if (e.has_str1)
            out.write(e.str1.c_str(), e.str1.size() + 1);
        if (e.has_str2)
            out.write(e.str2.c_str(), e.str2.size() + 1);
    }
    return 0;
}

// Sections path: Psych legacy / Kade / Psych 1.0 / NightmareVision.
// Handles array notes [ms, lane, len, type?] and dict notes {t, d, l, k?},
// sectionBeats, song.keys/lanes, song.format absolute-lane flag, inline
// lane<0 events, gfSection, and optional timeChanges BPM timeline.
static int PackSections(json &song, const std::string &in_path, double bpm_fallback,
                        const Timeline *ext_tl, const std::string &sides_arg)
{
    double bpm = JsonDouble(song.value("bpm", json()), 0.0);
    double speed = JsonDouble(song.value("speed", json()), 0.0);
    if (bpm <= 0.0)
    {
        if (bpm_fallback > 0.0)
            bpm = bpm_fallback;
        else if (ext_tl != nullptr && !ext_tl->segs.empty())
            bpm = ext_tl->segs.front().bpm;
        else
            throw std::runtime_error("song has no bpm (use --bpm)");
    }

    if (!song.contains("notes") || !song["notes"].is_array())
        throw std::runtime_error("song has no sections (notes array)");

    bool absolute = LooksAbsoluteFormat(song);

    // Explicit --sides override wins over auto-detection.
    if (sides_arg == "absolute")
        absolute = true;
    else if (sides_arg == "relative")
        absolute = false;

    // Key count: explicit keys field, else lane scan, else mania preset.
    uint16_t keys = 4;
    bool have_keys = false;
    if (song.contains("keys") && song["keys"].is_number_integer())
    {
        keys = song["keys"].get<uint16_t>();
        have_keys = true;
    }
    if (!have_keys)
    {
        uint16_t scanned = KeysFromLanes(song["notes"], 0);
        if (scanned != 0)
        {
            keys = scanned;
            have_keys = true;
        }
    }
    if (!have_keys)
        keys = ChartKey(song);
    uint16_t max_keys = keys * 2;
    uint8_t lanes = 2;
    if (song.contains("lanes") && song["lanes"].is_number_integer())
        lanes = (uint8_t)song["lanes"].get<int>();

    // Object notes are not enough to identify an absolute chart. Ticking and
    // other converted Psych charts use {t,d,l} objects while retaining
    // mustHitSection-relative ownership. NMV absolute charts identify
    // themselves with psych_v1/nmv2 or explicit keys/lanes metadata.
    if (!absolute && (song.contains("keys") || song.contains("lanes")))
    {
        bool any_dict = false;
        for (auto &sec : song["notes"])
        {
            if (!sec.is_object()) continue;
            auto it = sec.find("sectionNotes");
            if (it == sec.end() || !it->is_array()) continue;
            for (auto &n : *it)
                if (n.is_object()) any_dict = true;
        }
        if (any_dict)
            absolute = true;
    }

    std::cout << in_path << " format: sections (" << (absolute ? "absolute lanes" : "legacy relative lanes") << ")" << std::endl;

    // BPM timeline: caller's timeChanges wins, else legacy changeBPM chain.
    Timeline tl;
    bool use_changes = false;
    if (ext_tl != nullptr && !ext_tl->segs.empty())
    {
        tl = *ext_tl;
        use_changes = true;
    }
    else
    {
        // Build from the section changeBPM chain (uniform 16-step tiling,
        // exactly like the legacy timing math).
        double step_cursor = 0.0;
        double ms_cursor = 0.0;
        double cur_bpm = bpm;
        tl.segs.push_back(BpmSeg(0.0, 0.0, cur_bpm, 4.0, 4.0));
        for (auto &sec : song["notes"])
        {
            if (sec.is_object() && sec.value("changeBPM", false))
            {
                double nb = JsonDouble(sec.value("bpm", json()), 0.0);
                if (nb > 0.0 && nb != cur_bpm)
                {
                    cur_bpm = nb;
                    tl.segs.push_back({ms_cursor, step_cursor, cur_bpm, 4.0, 4.0});
                }
            }
            double crochet = (60000.0 / cur_bpm) / 4.0;
            step_cursor += 16.0;
            ms_cursor += 16.0 * crochet;
        }
    }

    std::vector<Section> sections;
    std::vector<Note> notes;
    std::vector<Event> events;
    std::vector<FocusSeg> segs; // NMV Move Camera focus segments
    std::set<std::string> warned;
    int score = 0;

    // Legacy millisecond timing state (kept for charts without timeChanges
    // so their output stays identical).
    double crochet = (60.0 / bpm) * 1000.0;
    double step_crochet = crochet / 4;
    uint64_t milli_base = 0;
    uint64_t step_base = 0;
    uint64_t section_end = 0;
    std::vector<TimingSegment> timing;
    timing.push_back({0.0, 0, step_crochet});

    auto &secs = song["notes"];
    for (size_t si = 0; si < secs.size(); si++)
    {
        auto &sec = secs[si];
        bool is_opponent_sec = sec.value("mustHitSection", json()) != json(true);
        bool is_alt = sec.value("altAnim", false);
        bool is_gf = sec.value("gfSection", false);

        if (!use_changes && sec.value("changeBPM", false))
        {
            milli_base += (uint64_t)(step_crochet * (double)(section_end - step_base));
            step_base = section_end;
            bpm = JsonDouble(sec.value("bpm", json()), bpm);
            crochet = (60.0 / bpm) * 1000.0;
            step_crochet = crochet / 4;
            timing.push_back({(double)milli_base, step_base, step_crochet});
            std::cout << "chg bpm: " << bpm << " step_crochet: " << step_crochet
                      << " milli_base: " << milli_base << " step_base: " << step_base << std::endl;
        }

        Section new_section;
        new_section.end = (section_end += 16) * 12;
        double sec_bpm = use_changes ? tl.BpmAtStep((double)(section_end - 16)) : bpm;
        new_section.flag = BpmFlag(sec_bpm);
        if (is_opponent_sec)
            new_section.flag |= SECTION_FLAG_OPPFOCUS;
        sections.push_back(new_section);

        if (!sec.is_object())
            continue;
        auto nit = sec.find("sectionNotes");
        if (nit == sec.end() || !nit->is_array())
            continue;

        for (auto &n : *nit)
        {
            double ms = 0.0;
            long lane_raw = 0;
            double len_ms = 0.0;
            json kind;
            bool have_kind = false;
            			bool is_dict = n.is_object();
			bool is_alt_chart = is_dict && n.value("__alt_chart", false);
			bool is_alt_bg = is_alt_chart && n.value("__alt_bg", true);
			std::string alt_bg_side = is_alt_chart ? LowerString(n.value("__alt_bg_side", "both")) : "both";
			std::string alt_target = is_alt_chart ? LowerString(n.value("__alt_target", "opponent2")) : "";

            			if (is_dict)
            {
                ms = JsonDouble(n.value("t", json()), 0.0);
                auto d = n.find("d");
                if (d == n.end() || !d->is_number_integer())
                    continue;
                lane_raw = d->get<long>();
                len_ms = JsonDouble(n.value("l", json()), 0.0);
                // Note kind: "k" (V-Slice) or "nt" (NightmareVision alias).
                auto k = n.find("k");
                if (k == n.end())
                    k = n.find("nt");
                if (k != n.end())
                {
                    kind = *k;
                    have_kind = true;
                }
            }
            else if (n.is_array() && n.size() >= 2 && n[1].is_number_integer())
            {
                ms = JsonDouble(n[0], 0.0);
                lane_raw = n[1].get<long>();
                if (n.size() > 2)
                    len_ms = JsonDouble(n[2], 0.0);
                if (n.size() > 3)
                {
                    kind = n[3];
                    have_kind = true;
                }
            }
            else
            {
                continue;
            }

            // Inline event notes (Psych/NMV lane<0 convention)
            if (lane_raw < 0)
            {
                std::string nm = "", v1 = "", v2 = "";
                if (is_dict)
                {
                    // not a real case; dict events live in song.events
                }
                else if (n.is_array())
                {
                    nm = n.size() > 2 ? JsonString(n[2]) : "";
                    v1 = n.size() > 3 ? JsonString(n[3]) : "";
                    v2 = n.size() > 4 ? JsonString(n[4]) : "";
                }
                if (!nm.empty() || !v1.empty() || !v2.empty())
                {
                    uint64_t pos = use_changes
                        ? (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5)
                        : EventPosFromMilli(ms, timing);
                    AppendSharedEvent(nm, v1, v2, pos, events, segs);
                }
                continue;
            }

            // Lane -> absolute lane + side
            long lane_abs;
            bool is_opp;
            if (absolute)
            {
                // Absolute lanes (psych_v1 / nmv2 / explicit NMV metadata):
                // 0..keys-1 player, keys..2*keys-1 opponent.
                lane_abs = lane_raw;
                is_opp = lane_abs >= keys;
            }
            else
            {
                // Legacy relative: remap through mustHitSection.
                lane_abs = lane_raw;
                is_opp = false;
                if (!is_opponent_sec && lane_abs >= keys)
                    is_opp = true;
                if (is_opponent_sec && lane_abs < keys)
                    is_opp = true;
                if (is_opponent_sec)
                    lane_abs = (lane_abs + keys) % max_keys;
            }
            if (lane_abs < 0)
                continue;
            uint32_t lane = (uint32_t)(lane_abs % max_keys);

            uint32_t flags = 0;
            std::string kind_str = have_kind ? JsonString(kind) : "";
            if (!is_dict)
            {
                // Legacy quirk, kept verbatim: an altAnim section forces alt
                // animation on opponent notes unless the note already says so.
                if (kind_str == "Alt Animation")
                    flags |= NOTE_FLAG_ALT_ANIM;
                else if (is_opp && is_alt)
                    flags |= NOTE_FLAG_ALT_ANIM;
            }
            if (have_kind && (kind.is_string() || kind.is_number()))
                flags |= MapNoteKindJson(kind, warned);
            if (is_dict)
            {
                // NMV/Psych rule for dict notes: an explicit kind wins, an
                // empty one takes the section alt animation.
                if ((kind_str.empty() || kind_str == "normal") && is_opp && is_alt)
                    flags |= NOTE_FLAG_ALT_ANIM;
            }
            			if (LowerString(kind_str) == "fx")
                				lane = 4;
			if (is_alt_chart)
			{
				bool side_ok = alt_bg_side == "both" || alt_bg_side == "none" ||
				               (alt_bg_side == "player" && !is_opp) ||
				               (alt_bg_side == "opponent" && is_opp);
				flags |= NOTE_FLAG_ALTCHART;
				if (is_alt_bg && alt_bg_side != "none" && side_ok)
					flags |= NOTE_FLAG_ALT_BG;
				if (alt_target == "opponent2" || alt_target == "ochar2" || alt_target == "dad2")
					flags |= NOTE_FLAG_ALT_OPP2;
				else if (alt_target == "player2" || alt_target == "pchar2" || alt_target == "bf2")
					flags |= NOTE_FLAG_ALT_P2;
			}
            if (is_gf && !(flags & (NOTE_FLAG_MINE | NOTE_FLAG_DANGER | NOTE_FLAG_STATIC |
                                    NOTE_FLAG_PHANTOM | NOTE_FLAG_POLICE | NOTE_FLAG_MAGIC)))
                flags |= NOTE_FLAG_GFDUO;

            uint64_t pos;
            double crochet_here;
            if (use_changes)
            {
                pos = (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5);
                crochet_here = (60000.0 / tl.BpmAtMs(ms)) / tl.StepsPerBeatAtMs(ms);
            }
            else
            {
                // Legacy millisecond mapping (kept exact, including the
                // uint truncation of the note time).
                uint64_t ms_trunc = (uint64_t)ms;
                pos = (step_base * 12) + PosRound((double)(ms_trunc - milli_base) * 12.0, step_crochet);
                crochet_here = step_crochet;
            }
            uint64_t extras = 0;
            if (len_ms > 0.0)
            {
                long r = (long)std::floor(len_ms / crochet_here + 0.5);
                extras = r > 0 ? (uint64_t)r : 0;
            }
            // Legacy quirk: one sustain segment per rounded step of length.
            EmitSustains(notes, pos, lane | flags, lane, is_opp ? 1 : 0, extras, score);
        }
    }

    // Legacy Psych events array [[ms, [[name, v1, v2], ...]], ...]
    if (song.contains("events") && song["events"].is_array())
    {
        for (auto &e : song["events"])
        {
            if (!e.is_array() || e.size() < 2)
                continue;
            double ms = JsonDouble(e[0], 0.0);
            uint64_t pos = use_changes
                ? (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5)
                : EventPosFromMilli(ms, timing);
            if (!e[1].is_array())
                continue;
            for (auto &evj : e[1])
            {
                // pos goes on BEFORE Events_Read: unknown event names push
                // nothing, and must not retarget the previous event.
                Event new_event;
                new_event.pos = pos;
                Events_Read(evj, new_event, events, &segs, pos);
            }
        }
    }

    // NightmareVision dict events [{strumTime, events: [{type, values}]},
    // ...] live in the same song.events array.
    if (song.contains("events") && song["events"].is_array())
    {
        for (auto &e : song["events"])
        {
            if (!e.is_object())
                continue;
            auto st = e.find("strumTime");
            auto es = e.find("events");
            if (st == e.end() || es == e.end() || !es->is_array())
                continue;
            double ms = JsonDouble(*st, 0.0);
            uint64_t pos = use_changes
                ? (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5)
                : EventPosFromMilli(ms, timing);
            for (auto &sub : *es)
            {
                if (!sub.is_object())
                    continue;
                std::string type = JsonString(sub.value("type", json()));
                std::vector<std::string> values;
                auto vv = sub.find("values");
                if (vv != sub.end() && vv->is_array())
                    for (auto &v : *vv)
                        values.push_back(JsonString(v));
                auto val = [&](size_t k) -> std::string {
                    return k < values.size() ? values[k] : "";
                };
                if (!AppendSharedEvent(type, val(0), val(1), pos, events, segs))
                {
                    static std::set<std::string> w;
                    if (w.insert(type).second)
                        std::cout << "warning: NMV event '" << type << "' has no PSX mapping, skipped" << '\n';
                }
            }
        }
    }

    // Camera focus segments refine section focus (legacy charts have none,
    // so their mustHitSection output is untouched). Sections keep their own
    // focus until the first segment reaches them.
    if (!segs.empty())
    {
        std::sort(segs.begin(), segs.end(),
                  [](const FocusSeg &a, const FocusSeg &b) { return a.step < b.step; });
        // Re-resolve section focus from segments (sections tile 16 steps).
        size_t si = 0;
        uint8_t focus = 0;
        bool have_seg = false;
        for (size_t sxi = 0; sxi < sections.size(); sxi++)
        {
            double step = (double)sxi * 16.0;
            while (si < segs.size() && segs[si].step <= step)
            {
                focus = segs[si].focus;
                have_seg = true;
                si++;
            }
            if (!have_seg)
                continue;
            sections[sxi].flag &= ~(SECTION_FLAG_OPPFOCUS | SECTION_FLAG_GFFOCUS | SECTION_FLAG_P1FOCUS | SECTION_FLAG_P2FOCUS | SECTION_FLAG_OPP2FOCUS);
            if (focus == 1)
                sections[sxi].flag |= SECTION_FLAG_OPPFOCUS;
            else if (focus == 2)
                sections[sxi].flag |= SECTION_FLAG_GFFOCUS;
            else if (focus == 3)
                sections[sxi].flag |= SECTION_FLAG_P1FOCUS;
            else if (focus == 4)
                sections[sxi].flag |= SECTION_FLAG_P2FOCUS;
            else if (focus == 5)
                sections[sxi].flag |= SECTION_FLAG_OPP2FOCUS;
        }
    }

    std::cout << in_path << " ini bpm: " << bpm << " keys: " << keys << std::endl;
    if (sections.empty())
        throw std::runtime_error("song has no sections to pack");
    return WriteChart(in_path, speed, keys, lanes, sections, notes, events, score);
}

// Synthesized sections for section-less families (VSlice notes dict,
// Codename strumLines). Sections tile measures (beatsPerMeasure *
// stepsPerBeat, default 16); BPM flags come from the timeline; focus comes
// from focus events, else per-section note majority.
static int PackSynth(const std::string &in_path, double speed, uint16_t keys,
                     const std::vector<ParsedNote> &parsed, const Timeline &tl,
                     std::vector<FocusSeg> segs, std::vector<Event> &events, int score)
{
    uint16_t max_keys = keys * 2;
    std::vector<Section> sections;
    std::vector<Note> notes;

    double last_step = 0.0;
    for (auto &pn : parsed)
    {
        double s = tl.StepOfMs(pn.ms);
        double sus_steps = pn.len_ms > 0.0
            ? pn.len_ms / ((60000.0 / tl.BpmAtMs(pn.ms)) / tl.StepsPerBeatAtMs(pn.ms))
            : 0.0;
        last_step = std::max(last_step, s + sus_steps);
    }
    for (auto &ev : events)
        last_step = std::max(last_step, (double)ev.pos / 12.0);

    std::sort(segs.begin(), segs.end(),
              [](const FocusSeg &a, const FocusSeg &b) { return a.step < b.step; });

    // Tile sections from step 0.
    struct TempSec { double start, end; };
    std::vector<TempSec> tmp;
    double cursor = 0.0;
    if (last_step < 0.0)
        last_step = 0.0;
    while (cursor <= last_step)
    {
        double mlen = tl.BeatsPerMeasureAtStep(cursor) * tl.SegAtStep(cursor).stepsPerBeat;
        if (!(mlen > 0.0))
            mlen = 16.0;
        if (mlen < 1.0)
            mlen = 1.0;
        tmp.push_back({cursor, cursor + mlen});
        cursor += mlen;
        if (tmp.size() > 4096)
            break;
    }
    if (tmp.empty())
        tmp.push_back({0.0, 16.0});

    for (auto &t : tmp)
    {
        Section sec;
        sec.end = (uint64_t)std::floor(t.end * 12.0 + 0.5);
        sec.flag = BpmFlag(tl.BpmAtStep(t.start));
        		uint8_t focus;
        		if (!segs.empty())
        		{
        			focus = 1;
        			for (auto &sg : segs)
        			{
        				if (sg.step > t.start)
        					break;
        				focus = sg.focus;
        			}
        		}
        		else
        		{
        			// Note majority in this section.
        			long p = 0, o = 0;
        			for (auto &pn : parsed)
        			{
        				double s = tl.StepOfMs(pn.ms);
        				if (s >= t.start && s < t.end)
        					(pn.is_opponent ? o : p)++;
        			}
        			focus = (o >= p) ? 1 : 0;
        		}
        		if (focus == 1)
        			sec.flag |= SECTION_FLAG_OPPFOCUS;
        		else if (focus == 2)
        			sec.flag |= SECTION_FLAG_GFFOCUS;
        		else if (focus == 3)
        			sec.flag |= SECTION_FLAG_P1FOCUS;
        		else if (focus == 4)
        			sec.flag |= SECTION_FLAG_P2FOCUS;
        		else if (focus == 5)
        			sec.flag |= SECTION_FLAG_OPP2FOCUS;
        sections.push_back(sec);
    }

    for (auto &pn : parsed)
    {
        uint64_t pos = (uint64_t)std::floor(tl.StepOfMs(pn.ms) * 12.0 + 0.5);
        double crochet = (60000.0 / tl.BpmAtMs(pn.ms)) / tl.StepsPerBeatAtMs(pn.ms);
        uint64_t extras = 0;
        if (pn.len_ms > 0.0)
        {
            long r = (long)std::floor(pn.len_ms / crochet + 0.5);
            extras = r > 0 ? (uint64_t)r : 0;
        }
        uint32_t lane = (uint32_t)(pn.lane % max_keys);
        EmitSustains(notes, pos, lane | pn.flags, lane, pn.is_opponent ? 1 : 0, extras, score);
    }

    return WriteChart(in_path, speed, keys, 2, sections, notes, events, score);
}

// V-Slice / base-game path.
static int PackVSlice(json &j, json &meta, bool has_meta, const std::string &in_path,
                      const std::string &diff_arg, double bpm_fallback)
{
    if (!j.contains("notes") || !j["notes"].is_object())
        throw std::runtime_error("VSlice chart has no notes object");
    std::string diff = PickVSliceDiff(j["notes"], diff_arg);
    std::cout << in_path << " format: V-Slice (difficulty \"" << diff << "\")" << std::endl;
    auto &nlist = j["notes"][diff];
    if (!nlist.is_array())
        throw std::runtime_error("VSlice notes for difficulty are not an array");

    double speed = 1.0;
    if (j.contains("scrollSpeed") && j["scrollSpeed"].is_object())
        speed = JsonDouble(j["scrollSpeed"].value(diff, json()), 1.0);

    // BPM timeline: --meta timeChanges wins, then inline timeChanges.
    Timeline tl;
    const json *changes = FindTimeChanges(j, meta, has_meta);
    if (changes == nullptr || !BuildTimelineFromChanges(*changes, bpm_fallback, tl))
        throw std::runtime_error("VSlice chart needs BPM info (--meta with timeChanges or --bpm)");

    // Key count from lane scan (VSlice d is absolute 0-7).
    long maxlane = -1;
    for (auto &n : nlist)
    {
        if (n.is_object())
        {
            auto d = n.find("d");
            if (d != n.end() && d->is_number_integer())
                maxlane = std::max(maxlane, d->get<long>());
        }
    }
    uint16_t keys = 4;
    if (maxlane >= 0 && ((maxlane + 1) % 2 == 0))
    {
        long k = (maxlane + 1) / 2;
        if (k == 4 || k == 5 || k == 6 || k == 7 || k == 9)
            keys = (uint16_t)k;
    }

    std::set<std::string> warned;
    std::vector<ParsedNote> parsed;
    for (auto &n : nlist)
    {
        if (!n.is_object())
            continue;
        auto d = n.find("d");
        auto t = n.find("t");
        if (d == n.end() || t == n.end() || !d->is_number_integer())
            continue;
        ParsedNote pn;
        pn.ms = JsonDouble(*t, 0.0);
        pn.lane = (int)d->get<long>();
        double len = 0.0;
        auto l = n.find("l");
        if (l != n.end())
            len = JsonDouble(*l, 0.0);
        json kind;
        bool have_kind = false;
        auto k = n.find("k");
        if (k != n.end())
        {
            kind = *k;
            have_kind = true;
        }
        pn.flags = have_kind ? MapNoteKindJson(kind, warned) : 0;
        if (have_kind && LowerString(JsonString(kind)) == "fx")
            pn.lane = 4;
        // V-Slice sustains start half a step crochet later (moonchart).
        double crochet = (60000.0 / tl.BpmAtMs(pn.ms)) / tl.StepsPerBeatAtMs(pn.ms);
        pn.len_ms = (len > 0.0) ? len + crochet * 0.5 : 0.0;
        pn.is_opponent = pn.lane >= keys;
        parsed.push_back(pn);
    }

    std::vector<Event> events;
    std::vector<FocusSeg> segs;
    if (j.contains("events") && j["events"].is_array())
    {
        for (auto &e : j["events"])
        {
            if (!e.is_object())
                continue;
            double ms = JsonDouble(e.value("t", json()), 0.0);
            std::string name = JsonString(e.value("e", json()));
            auto v = e.find("v");
            uint64_t pos = (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5);
            std::string event_name = CanonicalEventName(name);
            std::string value1;
            std::string value2;
            if (v != e.end() && v->is_array())
            {
                if (!v->empty()) value1 = JsonString((*v)[0]);
                if (v->size() > 1) value2 = JsonString((*v)[1]);
            }
            else if (v != e.end() && v->is_object())
            {
                if (event_name == "Move Camera")
                {
                    auto ch = v->find("char");
                    value1 = (ch == v->end()) ? "dad" : JsonString(*ch);
                }
                else if (event_name == "Play Animation")
                {
                    value1 = JsonString(v->value("anim", json()));
                    value2 = JsonString(v->value("target", json()));
                }
                else if (event_name == "Set Zoom")
                    value1 = JsonString(v->value("zoom", json()));
                else if (event_name == "Add Camera Zoom")
                {
                    value1 = JsonString(v->value("game", v->value("camera", v->value("camZoom", json()))));
                    value2 = JsonString(v->value("hud", v->value("hudZoom", json())));
                }
                else
                {
                    value1 = JsonString(v->value("value1", json()));
                    value2 = JsonString(v->value("value2", json()));
                }
            }
            else if (v != e.end())
                value1 = JsonString(*v);

            if (event_name == "Move Camera" && v != e.end() && v->is_number_integer())
            {
                long ch = v->get<long>();
                value1 = ch == 2 ? "gf" : (ch == 0 ? "dad" : "bf");
            }
            if (!AppendSharedEvent(name, value1, value2, pos, events, segs))
            {
                static std::set<std::string> w;
                if (w.insert(name).second)
                    std::cout << "warning: VSlice event '" << name << "' has no PSX mapping, skipped" << '\n';
            }
        }
    }

    int score = 0;
    return PackSynth(in_path, speed, keys, parsed, tl, segs, events, score);
}

// CodenameEngine path.
static int PackCNE(json &j, json &meta, bool has_meta, const std::string &in_path,
                   double bpm_fallback)
{
    std::cout << in_path << " format: CodenameEngine" << std::endl;
    if (!j.contains("strumLines") || !j["strumLines"].is_array())
        throw std::runtime_error("Codename chart has no strumLines");

    // Meta: embedded `meta` object wins, else --meta file.
    json eff_meta;
    if (j.contains("meta") && j["meta"].is_object())
        eff_meta = j["meta"];
    else if (has_meta)
        eff_meta = meta;
    double bpm = JsonDouble(eff_meta.value("bpm", json()), 0.0);
    double stepsPerBeat = JsonDouble(eff_meta.value("stepsPerBeat", json()), 4.0);
    double beatsPerMeasure = JsonDouble(eff_meta.value("beatsPerMeasure", json()), 4.0);
    if (stepsPerBeat <= 0.0) stepsPerBeat = 4.0;
    if (beatsPerMeasure <= 0.0) beatsPerMeasure = 4.0;
    if (bpm <= 0.0)
    {
        if (bpm_fallback > 0.0)
            bpm = bpm_fallback;
        else
            throw std::runtime_error("Codename chart needs BPM (meta bpm or --bpm)");
    }
    double speed = JsonDouble(j.value("scrollSpeed", json()), 1.0);

    // Note type table (index 0 is always default).
    std::vector<std::string> type_table;
    type_table.push_back("");
    if (j.contains("noteTypes") && j["noteTypes"].is_array())
        for (auto &t : j["noteTypes"])
            if (t.is_string() && !t.get<std::string>().empty())
                type_table.push_back(t.get<std::string>());

    // Timeline from meta BPM + BPM/TimeSig change events.
    struct RawEv { double ms; std::string name; std::vector<json> params; };
    std::vector<RawEv> raws;
    if (j.contains("events") && j["events"].is_array())
    {
        for (auto &e : j["events"])
        {
            if (!e.is_object())
                continue;
            RawEv r;
            r.ms = JsonDouble(e.value("time", json()), 0.0);
            r.name = JsonString(e.value("name", json()));
            auto p = e.find("params");
            if (p != e.end() && p->is_array())
                for (auto &v : *p)
                    r.params.push_back(v);
            raws.push_back(r);
        }
        std::sort(raws.begin(), raws.end(),
                  [](const RawEv &a, const RawEv &b) { return a.ms < b.ms; });
    }
    Timeline tl;
    {
        // Base segment + one segment per BPM/TimeSig change.
        struct Pt { double ms; double bpm; double spb; double bpm_m; };
        std::vector<Pt> pts = {{0.0, bpm, stepsPerBeat, beatsPerMeasure}};
        auto bpmAt = [&](double ms) {
            double b = bpm;
            for (auto &r : raws)
            {
                if (r.ms > ms) break;
                if (r.name == "BPM Change" && !r.params.empty())
                    b = JsonDouble(r.params[0], b);
            }
            return b;
        };
        auto sigAt = [&](double ms) -> std::pair<double, double> {
            double bm = beatsPerMeasure, sp = stepsPerBeat;
            for (auto &r : raws)
            {
                if (r.ms > ms) break;
                if (r.name == "Time Signature Change" && r.params.size() >= 1)
                {
                    bm = JsonDouble(r.params[0], bm);
                    if (r.params.size() >= 3 && r.params[2].is_boolean() && r.params[2].get<bool>() && r.params.size() >= 2)
                        sp = JsonDouble(r.params[1], sp);
                    else if (r.params.size() >= 2)
                    {
                        double denom = JsonDouble(r.params[1], 4.0);
                        sp = denom > 0.0 ? std::floor(16.0 / denom) : 4.0;
                    }
                }
            }
            return {bm, sp};
        };
        for (auto &r : raws)
        {
            if (r.name != "BPM Change" && r.name != "Time Signature Change")
                continue;
            // (dedupe identical timestamps)
            if (!pts.empty() && pts.back().ms == r.ms)
                pts.pop_back();
            auto sg = sigAt(r.ms);
            pts.push_back({r.ms, bpmAt(r.ms), sg.second, sg.first});
        }
        double step_cursor = 0.0;
        for (size_t k = 0; k < pts.size(); k++)
        {
            if (k > 0)
            {
                const BpmSeg &prev = tl.segs.back();
                double crochet = (60000.0 / prev.bpm) / prev.stepsPerBeat;
                step_cursor = prev.step + (pts[k].ms - prev.ms) / crochet;
            }
            tl.segs.push_back(BpmSeg(pts[k].ms, step_cursor, pts[k].bpm, pts[k].spb, pts[k].bpm_m));
        }
    }

    // Strumline layout: cumulative lanes; boyfriend = player, dad = opponent,
    // girlfriend notes are GF-sung (packed with GFSING onto shared lanes is
    // lossy, so they are counted and skipped - documented).
    struct Line { int base; int keyCount; int side; }; // side 0 player, 1 opp, 2 gf-skip
    std::vector<Line> lines;
    int keys = 0;
    int gf_skipped = 0;
    {
        int offset = 0;
        for (auto &sl : j["strumLines"])
        {
            if (!sl.is_object())
                continue;
            bool visible = sl.value("visible", true);
            int kc = (int)JsonDouble(sl.value("keyCount", json()), 4.0);
            if (kc <= 0) kc = 4;
            std::string pos = LowerString(JsonString(sl.value("position", json())));
            int tp = (int)JsonDouble(sl.value("type", json()), -1);
            int side = -1;
            if (pos == "boyfriend" || tp == 1) side = 0;
            else if (pos == "dad" || pos == "opponent" || tp == 0) side = 1;
            else side = 2;
            if (!visible && side == 2)
            {
                // hidden non-gameplay line (default girlfriend strums)
                lines.push_back({-1, kc, 2});
                continue;
            }
            lines.push_back({offset, kc, side});
            if (side == 0 && keys == 0)
                keys = kc;
            offset += kc;
        }
    }
    if (keys == 0)
        keys = 4;
    if (!(keys == 4 || keys == 5 || keys == 6 || keys == 7 || keys == 9))
    {
        std::cout << "warning: unusual key count " << keys << ", continuing anyway" << '\n';
    }

    std::set<std::string> warned;
    std::vector<ParsedNote> parsed;
    std::vector<Event> events;
    std::vector<FocusSeg> segs;
    {
        size_t li = 0;
        for (auto &sl : j["strumLines"])
        {
            if (!sl.is_object() || li >= lines.size())
            {
                li++;
                continue;
            }
            Line ln = lines[li++];
            auto nit = sl.find("notes");
            if (nit == sl.end() || !nit->is_array())
                continue;
            for (auto &n : *nit)
            {
                if (!n.is_object())
                    continue;
                int id = (int)JsonDouble(n.value("id", json()), 0.0);
                if (id == -1)
                {
                    // Forever Engine event note: parse its events array
                    auto evit = n.find("events");
                    if (evit != n.end() && evit->is_array())
                    {
                        double ms = JsonDouble(n.value("time", json()), 0.0);
                        uint64_t pos = (uint64_t)std::floor(tl.StepOfMs(ms) * 12.0 + 0.5);
                        for (auto &evj : *evit)
                        {
                            if (!evj.is_object())
                                continue;
                            std::string name = JsonString(evj.value("name", evj.value("e", json())));
                            std::string v1 = "";
                            std::string v2 = "";
                            auto pv = evj.find("params");
                            if (pv != evj.end() && pv->is_array())
                            {
                                if (!pv->empty()) v1 = JsonString((*pv)[0]);
                                if (pv->size() > 1) v2 = JsonString((*pv)[1]);
                            }
                            else
                            {
                                auto vv = evj.find("value");
                                if (vv != evj.end() && vv->is_array())
                                {
                                    if (!vv->empty()) v1 = JsonString((*vv)[0]);
                                    if (vv->size() > 1) v2 = JsonString((*vv)[1]);
                                }
                            }
                            json arr = json::array({name, v1, v2});
                            Event ne;
                            ne.pos = pos;
                            Events_Read(arr, ne, events, &segs, pos);
                        }
                    }
                    continue;
                }
                if (id < 0)
                    continue;
                int type = (int)JsonDouble(n.value("type", json()), 0.0);
                std::string kind = "";
                if (type > 0 && (size_t)type < type_table.size())
                    kind = type_table[(size_t)type];
                else if (type != 0)
                {
                    static std::set<int> w;
                    if (w.insert(type).second)
                        std::cout << "warning: note type index " << type << " out of range, packed as normal" << '\n';
                }
                ParsedNote pn;
                pn.ms = JsonDouble(n.value("time", json()), 0.0);
                pn.len_ms = JsonDouble(n.value("sLen", json()), 0.0);
                if (pn.len_ms < 0.0)
                    pn.len_ms = 0.0;
                pn.flags = MapNoteKind(kind, warned);
                int lane_in_line = id % ln.keyCount;
                if (ln.side == 2)
                {
                    gf_skipped++;
                    continue;
                }
                pn.lane = (ln.side == 0 ? 0 : keys) + (lane_in_line % keys);
                pn.is_opponent = (ln.side == 1);
                parsed.push_back(pn);
            }
        }
    }
    if (gf_skipped > 0)
        std::cout << "warning: skipped " << gf_skipped << " girlfriend-strumline notes (no PSX lane)" << '\n';

    for (auto &r : raws)
    {
        uint64_t pos = (uint64_t)std::floor(tl.StepOfMs(r.ms) * 12.0 + 0.5);
        if (r.name == "BPM Change" || r.name == "Time Signature Change")
            continue; // consumed by the timeline

        std::string canonical_name = CanonicalEventName(r.name);
        std::string event_name = r.name;
        std::string value1 = r.params.empty() ? "" : JsonString(r.params[0]);
        std::string value2 = r.params.size() < 2 ? "" : JsonString(r.params[1]);
        if (canonical_name == "Move Camera" && !r.params.empty())
        {
            event_name = "Move Camera";
        }
        else if (canonical_name == "Play Animation" && r.params.size() >= 2)
        {
            event_name = "Play Animation";
            value1 = JsonString(r.params[1]);
            value2 = JsonString(r.params[0]);
        }
        else if (LowerString(r.name) == "camera zoom" && r.params.size() >= 2)
        {
            event_name = "Set Zoom";
            value1 = JsonString(r.params[1]);
            value2 = "";
        }

        if (!AppendSharedEvent(event_name, value1, value2, pos, events, segs))
        {
            static std::set<std::string> w;
            if (w.insert(r.name).second)
                std::cout << "warning: CNE event '" << r.name << "' has no PSX mapping, skipped" << '\n';
        }
    }

    int score = 0;
    return PackSynth(in_path, speed, (uint16_t)keys, parsed, tl, segs, events, score);
}

// Merge alternate notes into V-Slice chart (per-difficulty notes object)
static void MergeAlternateVSlice(json &j, const json &alt_j, const std::string &diff,
                                 bool alt_bg, const std::string &alt_side)
{
    if (!j.contains("notes") || !j["notes"].is_object() ||
        !alt_j.contains("notes") || !alt_j["notes"].is_object())
        throw std::runtime_error("--alt requires V-Slice notes object in both charts");

    if (!j["notes"].contains(diff) || !j["notes"][diff].is_array() ||
        !alt_j["notes"].contains(diff) || !alt_j["notes"][diff].is_array())
        throw std::runtime_error("--alt requires same difficulty in both V-Slice charts");

    auto &base = j["notes"][diff];
    const auto &extra = alt_j["notes"][diff];
    std::string default_target = LowerString(alt_j.value("alt_character", "opponent2"));

    for (auto n : extra)
    {
        json tagged;
        if (n.is_object())
        {
            tagged = n;
            tagged["__alt_chart"] = true;
        }
        else
        {
            continue;
        }
        bool note_bg = alt_bg;
        std::string note_side = alt_side;
        std::string note_target = default_target;
        if (n.is_object())
        {
            if (n.contains("alt_bg") && n["alt_bg"].is_boolean())
                note_bg = n["alt_bg"].get<bool>();
            if (n.contains("alt_bg_side") && n["alt_bg_side"].is_string())
                note_side = LowerString(n["alt_bg_side"].get<std::string>());
            if (n.contains("alt_character") && n["alt_character"].is_string())
                note_target = LowerString(n["alt_character"].get<std::string>());
        }
        tagged["__alt_bg"] = note_bg;
        tagged["__alt_bg_side"] = note_side;
        tagged["__alt_target"] = note_target;
        base.push_back(tagged);
    }
}

// Merge alternate notes into CNE chart (strumLines notes)
static void MergeAlternateCNE(json &j, const json &alt_j, bool alt_bg, const std::string &alt_side)
{
    if (!j.contains("strumLines") || !j["strumLines"].is_array() ||
        !alt_j.contains("strumLines") || !alt_j["strumLines"].is_array())
        throw std::runtime_error("--alt requires strumLines array in both CNE charts");

    if (j["strumLines"].size() != alt_j["strumLines"].size())
        throw std::runtime_error("--alt requires same number of strumLines in both CNE charts");

    std::string default_target = LowerString(alt_j.value("alt_character", "opponent2"));

    for (size_t li = 0; li < j["strumLines"].size(); li++)
    {
        auto &base_sl = j["strumLines"][li];
        const auto &extra_sl = alt_j["strumLines"][li];

        if (!base_sl.is_object() || !extra_sl.is_object())
            continue;

        auto nit = extra_sl.find("notes");
        if (nit == extra_sl.end() || !nit->is_array())
            continue;

        if (!base_sl.contains("notes") || !base_sl["notes"].is_array())
            base_sl["notes"] = json::array();

        auto &base_notes = base_sl["notes"];
        const auto &extra_notes = *nit;

        for (auto n : extra_notes)
        {
            json tagged;
            if (n.is_object())
            {
                tagged = n;
                tagged["__alt_chart"] = true;
            }
            else
            {
                continue;
            }
            bool note_bg = alt_bg;
            std::string note_side = alt_side;
            std::string note_target = default_target;
            if (n.is_object())
            {
                if (n.contains("alt_bg") && n["alt_bg"].is_boolean())
                    note_bg = n["alt_bg"].get<bool>();
                if (n.contains("alt_bg_side") && n["alt_bg_side"].is_string())
                    note_side = LowerString(n["alt_bg_side"].get<std::string>());
                if (n.contains("alt_character") && n["alt_character"].is_string())
                    note_target = LowerString(n["alt_character"].get<std::string>());
            }
            tagged["__alt_bg"] = note_bg;
            tagged["__alt_bg_side"] = note_side;
            tagged["__alt_target"] = note_target;
            base_notes.push_back(tagged);
        }
    }
}

static void MergeAlternateSections(json &song, const json &alt_song, bool alt_bg, const std::string &alt_side)
{
    if (!song.contains("notes") || !song["notes"].is_array() ||
        !alt_song.contains("notes") || !alt_song["notes"].is_array())
        throw std::runtime_error("--alt currently requires section-based charts");

    auto &base = song["notes"];
    const auto &extra = alt_song["notes"];
    std::string default_target = LowerString(alt_song.value("alt_character", "opponent2"));
    for (size_t si = 0; si < extra.size(); si++)
    {
        if (!extra[si].is_object())
            continue;
        auto nit = extra[si].find("sectionNotes");
        if (nit == extra[si].end() || !nit->is_array())
            continue;
        if (si >= base.size())
            base.push_back(json::object({{"sectionNotes", json::array()}}));
        if (!base[si].is_object())
            base[si] = json::object();
        if (!base[si].contains("sectionNotes") || !base[si]["sectionNotes"].is_array())
            base[si]["sectionNotes"] = json::array();

        for (auto n : *nit)
        {
            json tagged;
            if (n.is_object())
            {
                tagged = n;
                tagged["__alt_chart"] = true;
            }
            else if (n.is_array() && n.size() >= 2)
            {
                tagged = json::object();
                tagged["t"] = n[0];
                tagged["d"] = n[1];
                if (n.size() > 2) tagged["l"] = n[2];
                if (n.size() > 3) tagged["k"] = n[3];
                tagged["__alt_chart"] = true;
            }
            else
                continue;
            bool note_bg = alt_bg;
            std::string note_side = alt_side;
            std::string note_target = default_target;
            if (n.is_object())
            {
                if (n.contains("alt_bg") && n["alt_bg"].is_boolean())
                    note_bg = n["alt_bg"].get<bool>();
                if (n.contains("alt_bg_side") && n["alt_bg_side"].is_string())
                    note_side = LowerString(n["alt_bg_side"].get<std::string>());
                if (n.contains("alt_character") && n["alt_character"].is_string())
                    note_target = LowerString(n["alt_character"].get<std::string>());
            }
            tagged["__alt_bg"] = note_bg;
            tagged["__alt_bg_side"] = note_side;
            tagged["__alt_target"] = note_target;
            base[si]["sectionNotes"].push_back(tagged);
        }
    }
}

static int PackChart(json &j, json &meta, bool has_meta, const std::string &in_path,
                     const std::string &diff_arg, double bpm_fallback,
                     const std::string &sides_arg, const std::string &alt_path,
                     const std::string &alt_mode, const std::string &alt_side)
{
    // Determine chart format first
    bool is_vslice = j.contains("version") && j.contains("scrollSpeed") && j.contains("notes") && j["notes"].is_object();
    bool is_cne = false;
    {
        auto cne = j.find("codenameChart");
        is_cne = (cne != j.end() && cne->is_boolean() && cne->get<bool>());
    }

    // Handle alt-notes merging before format-specific packing
    if (!alt_path.empty())
    {
        std::ifstream af(alt_path);
        if (!af.is_open())
            throw std::runtime_error("failed to open alternate chart " + alt_path);
        json aj;
        af >> aj;

        // The alternate chart can carry its own display configuration.
        // Command-line values remain defaults for charts without metadata.
        bool effective_bg = alt_mode == "bg";
        if (aj.contains("alt_mode") && aj["alt_mode"].is_string())
            effective_bg = LowerString(aj["alt_mode"].get<std::string>()) == "bg";
        if (aj.contains("alt_bg") && aj["alt_bg"].is_boolean())
            effective_bg = aj["alt_bg"].get<bool>();

        std::string effective_side = alt_side;
        if (aj.contains("alt_bg_side") && aj["alt_bg_side"].is_string())
            effective_side = LowerString(aj["alt_bg_side"].get<std::string>());

        if (is_vslice)
        {
            std::string diff = PickVSliceDiff(j["notes"], diff_arg);
            MergeAlternateVSlice(j, aj, diff, effective_bg, effective_side);
            std::cout << in_path << " alternate notes: " << alt_path
                      << " (" << (effective_bg ? "bg" : "hud")
                      << ", " << effective_side << ")" << std::endl;
        }
        else if (is_cne)
        {
            MergeAlternateCNE(j, aj, effective_bg, effective_side);
            std::cout << in_path << " alternate notes: " << alt_path
                      << " (" << (effective_bg ? "bg" : "hud")
                      << ", " << effective_side << ")" << std::endl;
        }
        // Section-based charts handled below
    }

    // V-Slice / base game: "version" + "scrollSpeed" with per-difficulty notes.
    if (is_vslice)
        return PackVSlice(j, meta, has_meta, in_path, diff_arg, bpm_fallback);

    // CodenameEngine: "codenameChart": true with strumLines.
    if (is_cne)
        return PackCNE(j, meta, has_meta, in_path, bpm_fallback);

    // Section families share {"song": {...}} (possibly nested).
    json song;
    if (j.contains("song") && j["song"].is_object())
    {
        // Tolerate double-nested {"song": {"song": {...}}}.
        if (j["song"].contains("notes") || j["song"].contains("song"))
            song = j["song"];
    }
    if (song.is_null())
        song = j;
    if (song.contains("song") && song["song"].is_object() && song["song"].contains("notes"))
        song = song["song"];

    if (!alt_path.empty())
    {
        std::ifstream af(alt_path);
        if (!af.is_open())
            throw std::runtime_error("failed to open alternate chart " + alt_path);
        json aj;
        af >> aj;
        json alt_song = aj;
        if (aj.contains("song") && aj["song"].is_object())
            alt_song = aj["song"];
        if (alt_song.contains("song") && alt_song["song"].is_object())
            alt_song = alt_song["song"];

        // The alternate chart can carry its own display configuration.
        // Command-line values remain defaults for charts without metadata.
        bool effective_bg = alt_mode == "bg";
        if (alt_song.contains("alt_mode") && alt_song["alt_mode"].is_string())
            effective_bg = LowerString(alt_song["alt_mode"].get<std::string>()) == "bg";
        if (alt_song.contains("alt_bg") && alt_song["alt_bg"].is_boolean())
            effective_bg = alt_song["alt_bg"].get<bool>();

        std::string effective_side = alt_side;
        if (alt_song.contains("alt_bg_side") && alt_song["alt_bg_side"].is_string())
            effective_side = LowerString(alt_song["alt_bg_side"].get<std::string>());
        MergeAlternateSections(song, alt_song, effective_bg, effective_side);
        std::cout << in_path << " alternate notes: " << alt_path
                  << " (" << (effective_bg ? "bg" : "hud")
                  << ", " << effective_side << ")" << std::endl;
    }

    // Optional external BPM timeline (NightmareVision timeChanges).
    Timeline ext_tl;
    const Timeline *extp = nullptr;
    {
        const json *changes = nullptr;
        auto c = song.find("timeChanges");
        if (c != song.end() && c->is_array() && !c->empty())
            changes = &(*c);
        if (changes == nullptr && has_meta)
        {
            auto m = meta.find("timeChanges");
            if (m != meta.end() && m->is_array() && !m->empty())
                changes = &(*m);
        }
        if (changes != nullptr)
        {
            double init_bpm = JsonDouble(song.value("bpm", json()), 0.0);
            if (init_bpm <= 0.0)
                init_bpm = bpm_fallback;
            if (BuildTimelineFromChanges(*changes, init_bpm, ext_tl))
            {
                extp = &ext_tl;
                std::cout << in_path << " timing: timeChanges (" << ext_tl.segs.size() << " segments)" << std::endl;
            }
            else if (init_bpm <= 0.0)
                std::cout << "warning: timeChanges unusable and no initial BPM, falling back to sections" << '\n';
        }
    }

    // Move Camera focus segments are collected inside PackSections (it owns
    // the timeline needed for ms->step); legacy charts have none, so their
    // mustHitSection output is untouched.
    return PackSections(song, in_path, bpm_fallback, extp, sides_arg);
}
