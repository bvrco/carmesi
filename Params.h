#pragma once
// Tabla única de parámetros: el motor, el plugin, los presets y la interfaz leen de aquí.
namespace cm {

// X(enum, id, nombre, min, max, defecto, tipo, opciones, unidad)
#define CM_PARAMS(X) \
 X(Power,      "power",     "On",           0,1,1,        Bool,  "", "") \
 X(InGain,     "in",        "Entrada",      -24,24,0,     Float, "", "dB") \
 X(OutGain,    "out",       "Salida",       -24,24,0,     Float, "", "dB") \
 X(TuneOn,     "tune_on",   "Tune",         0,1,1,        Bool,  "", "") \
 X(TuneMode,   "tune_mode", "Modo",         0,1,0,        Choice,"Lead|Dubs", "") \
 X(Key,        "key",       "Tonalidad",    0,11,0,       Choice,"C|C#|D|D#|E|F|F#|G|G#|A|A#|B", "") \
 X(Scale,      "scale",     "Escala",       0,8,2,        Choice,"Cromática|Mayor|Menor|Menor armónica|Penta mayor|Penta menor|Blues|Dórica|Mixolidia", "") \
 X(Retune,     "retune",    "Retune",       0,400,25,     Float, "", "ms") \
 X(Humanize,   "humanize",  "Humanize",     0,100,20,     Float, "", "%") \
 X(Flex,       "flex",      "Flex",         0,100,0,      Float, "", "%") \
 X(Vibrato,    "vibrato",   "Vibrato",      -100,100,0,   Float, "", "%") \
 X(LowLat,     "lowlat",    "Baja latencia",0,1,0,        Bool,  "", "") \
 X(HarmOn,     "harm_on",   "Harmony",      0,1,0,        Bool,  "", "") \
 X(Harm1,      "harm1",     "Voz 1",        0,7,3,        Choice,"Off|Octava abajo|3ª abajo|3ª arriba|4ª arriba|5ª arriba|6ª arriba|Octava arriba", "") \
 X(Harm2,      "harm2",     "Voz 2",        0,7,5,        Choice,"Off|Octava abajo|3ª abajo|3ª arriba|4ª arriba|5ª arriba|6ª arriba|Octava arriba", "") \
 X(HarmLevel,  "harm_lvl",  "Nivel voces",  -30,6,-8,     Float, "", "dB") \
 X(HarmWidth,  "harm_wid",  "Apertura",     0,100,70,     Float, "", "%") \
 X(PreOn,      "pre_on",    "Preamp",       0,1,1,        Bool,  "", "") \
 X(PreModel,   "pre_model", "Modelo",       0,5,1,        Choice,"Terciopelo|Consola|Cristal|Bulbo|FET|Moderno", "") \
 X(PreDrive,   "pre_drive", "Drive",        0,100,25,     Float, "", "%") \
 X(PreMix,     "pre_mix",   "Mezcla",       0,100,100,    Float, "", "%") \
 X(PreOut,     "pre_out",   "Nivel",        -12,12,0,     Float, "", "dB") \
 X(EqOn,       "eq_on",     "EQ",           0,1,1,        Bool,  "", "") \
 X(EqSub,      "eq_sub",    "Sub",          -12,12,0,     Float, "", "dB") \
 X(Eq40,       "eq_40",     "40 Hz",        -12,12,0,     Float, "", "dB") \
 X(Eq160,      "eq_160",    "160 Hz",       -12,12,0,     Float, "", "dB") \
 X(Eq650,      "eq_650",    "650 Hz",       -12,12,0,     Float, "", "dB") \
 X(Eq2k5,      "eq_2k5",    "2.5 kHz",      -12,12,0,     Float, "", "dB") \
 X(EqTrim,     "eq_trim",   "Trim",         -12,12,0,     Float, "", "dB") \
 X(LowCut,     "lowcut",    "Low Cut",      20,400,80,    Float, "", "Hz") \
 X(HiCut,      "hicut",     "Hi Cut",       3000,20000,20000, Float, "", "Hz") \
 X(DynOn,      "dyn_on",    "Dynamics",     0,1,1,        Bool,  "", "") \
 X(DynChar,    "dyn_char",  "Carácter",     0,2,0,        Choice,"Carmesí|Punch|Clean", "") \
 X(Comp,       "comp",      "Compresión",   0,100,40,     Float, "", "%") \
 X(Tape,       "tape",      "Cinta",        0,100,15,     Float, "", "%") \
 X(Color,      "color",     "Color",        -100,100,0,   Float, "", "%") \
 X(DeEss,      "deess",     "De-esser",     0,100,35,     Float, "", "%") \
 X(DeEssFreq,  "deess_f",   "Frecuencia",   3000,8000,5500, Float, "", "Hz") \
 X(Gate,       "gate",      "Gate",         -80,-20,-80,  Float, "", "dB") \
 X(AirOn,      "air_on",    "Air",          0,1,1,        Bool,  "", "") \
 X(AirFreq,    "air_freq",  "Banda",        0,4,2,        Choice,"2.5k|5k|10k|20k|40k", "") \
 X(AirGain,    "air_gain",  "Brillo",       0,15,3,       Float, "", "dB") \
 X(FxOn,       "fx_on",     "FX",           0,1,1,        Bool,  "", "") \
 X(FxFilter,   "fx_filter", "Filtro",       0,4,0,        Choice,"Off|Teléfono|Radio vieja|Megáfono|Bajo el agua", "") \
 X(Formant,    "formant",   "Formante",     -12,12,0,     Float, "", "st") \
 X(FormMove,   "form_move", "Move",         0,12,0,       Float, "", "st") \
 X(FormRate,   "form_rate", "Move rate",    0,7,6,        Choice,"1/16|1/8T|1/8|1/8D|1/4|1/4D|1/2|1/1", "") \
 X(Sat,        "sat",       "Saturación",   0,100,0,      Float, "", "%") \
 X(Crush,      "crush",     "Crush",        0,100,0,      Float, "", "%") \
 X(Chorus,     "chorus",    "Chorus",       0,100,0,      Float, "", "%") \
 X(Flanger,    "flanger",   "Flanger",      0,100,0,      Float, "", "%") \
 X(Doubler,    "doubler",   "Doubler",      0,100,0,      Float, "", "%") \
 X(Pan,        "pan",       "Autopan",      0,100,0,      Float, "", "%") \
 X(PanRate,    "pan_rate",  "Pan rate",     0,7,4,        Choice,"1/16|1/8T|1/8|1/8D|1/4|1/4D|1/2|1/1", "") \
 X(Echo,       "echo",      "Eco FX",       0,100,0,      Float, "", "%") \
 X(EchoRate,   "echo_rate", "Eco rate",     0,7,2,        Choice,"1/16|1/8T|1/8|1/8D|1/4|1/4D|1/2|1/1", "") \
 X(RevOn,      "rev_on",    "Reverb",       0,1,1,        Bool,  "", "") \
 X(RevType,    "rev_type",  "Tipo",         0,4,1,        Choice,"Hall|Plate|Room|Chamber|Ambiente", "") \
 X(RevMix,     "rev_mix",   "Mezcla",       0,100,18,     Float, "", "%") \
 X(RevDecay,   "rev_decay", "Decay",        0.2f,10,1.8f, Float, "", "s") \
 X(RevPre,     "rev_pre",   "Pre-delay",    0,200,25,     Float, "", "ms") \
 X(RevTone,    "rev_tone",  "Tono",         0,100,60,     Float, "", "%") \
 X(DlyOn,      "dly_on",    "Delay",        0,1,1,        Bool,  "", "") \
 X(DlyType,    "dly_type",  "Tipo delay",   0,1,0,        Choice,"Tape|Digital", "") \
 X(DlyPing,    "dly_ping",  "Ping-Pong",    0,1,1,        Bool,  "", "") \
 X(DlyRate,    "dly_rate",  "Rate",         0,7,4,        Choice,"1/16|1/8T|1/8|1/8D|1/4|1/4D|1/2|1/1", "") \
 X(DlyFb,      "dly_fb",    "Feedback",     0,90,30,      Float, "", "%") \
 X(DlyMix,     "dly_mix",   "Mezcla delay", 0,100,12,     Float, "", "%") \
 X(Duck,       "duck",      "Duck",         0,100,50,     Float, "", "%")

enum ParamId {
#define X(e,...) p##e,
 CM_PARAMS(X)
#undef X
 kNumParams
};

enum class Kind { Float, Bool, Choice };
struct ParamDef { const char* id; const char* name; float min, max, def; Kind kind; const char* choices; const char* unit; };

inline const ParamDef& paramDef(int i) {
    static const ParamDef defs[] = {
#define X(e,id,name,mn,mx,df,kind,ch,unit) { id, name, float(mn), float(mx), float(df), Kind::kind, ch, unit },
        CM_PARAMS(X)
#undef X
    };
    return defs[i];
}

enum ModuleBits { mTune = 1, mPre = 2, mEq = 4, mDyn = 8, mAir = 16, mFx = 32, mSpace = 64, mAll = 127 };

} // namespace cm
