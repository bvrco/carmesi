#pragma once
// 16 presets de fábrica en 4 carpetas. Solo se listan los valores que difieren del defecto.
namespace cm {
struct FactoryPreset { const char* folder; const char* name; const char* values; };

inline const FactoryPreset factoryPresets[] = {
 { "Lead", "Urban Lead", "retune=20;pre_model=1;pre_drive=30;eq_160=-2;eq_650=-1.5;eq_2k5=2;lowcut=90;comp=48;deess=40;air_gain=4;rev_type=1;rev_mix=14;dly_rate=4;dly_mix=10" },
 { "Lead", "Reggaeton Brillo", "retune=8;pre_model=5;pre_drive=35;eq_160=-3;eq_2k5=2.5;lowcut=110;dyn_char=1;comp=55;deess=50;air_freq=3;air_gain=6;doubler=18;rev_mix=12;dly_rate=3;dly_mix=14;dly_fb=25" },
 { "Lead", "Trap Hard Tune", "retune=0;humanize=0;pre_model=4;pre_drive=45;eq_650=-3;eq_2k5=2;lowcut=100;dyn_char=1;comp=62;tape=30;air_gain=5;rev_type=0;rev_mix=22;rev_decay=2.8;dly_rate=4;dly_mix=18;dly_fb=38" },
 { "Lead", "RnB Seda", "retune=70;humanize=55;flex=30;pre_model=0;pre_drive=28;eq_160=1;eq_650=-1.5;lowcut=70;dyn_char=0;comp=35;color=-10;air_freq=4;air_gain=5;rev_type=3;rev_mix=24;rev_decay=2.2;dly_mix=8" },
 { "Lead", "Drill Frontal", "retune=35;pre_model=4;pre_drive=40;eq_40=-3;eq_160=-1;eq_650=-2;eq_2k5=3.5;lowcut=120;dyn_char=1;comp=65;deess=45;gate=-52;air_gain=3;rev_type=2;rev_mix=10;rev_decay=0.8;dly_rate=2;dly_mix=9" },
 { "Dubs · Backs", "Dobles Abiertos", "tune_mode=1;retune=40;pre_drive=20;lowcut=160;eq_650=-2;comp=55;deess=55;doubler=70;rev_mix=22;dly_mix=8;eq_trim=-2" },
 { "Dubs · Backs", "Coro Amplio", "tune_mode=1;retune=50;harm_on=1;harm1=3;harm2=5;harm_lvl=-7;harm_wid=100;lowcut=180;comp=50;chorus=22;doubler=35;rev_type=0;rev_mix=34;rev_decay=3.2;dly_mix=6" },
 { "Dubs · Backs", "Afro Backs", "tune_mode=1;retune=30;harm_on=1;harm1=2;harm2=0;harm_lvl=-10;lowcut=150;eq_2k5=-1.5;comp=45;air_gain=4;doubler=50;rev_type=1;rev_mix=26;dly_ping=1;dly_rate=3;dly_mix=16" },
 { "Dubs · Backs", "Adlibs Atrás", "tune_mode=1;retune=10;lowcut=250;hicut=11000;comp=60;pan=35;pan_rate=6;rev_mix=30;rev_decay=2.6;dly_rate=3;dly_fb=45;dly_mix=24;duck=65" },
 { "FX Vocal", "Teléfono", "fx_filter=1;sat=25;comp=55;air_on=0;rev_mix=6;dly_mix=6" },
 { "FX Vocal", "Radio Vieja", "fx_filter=2;sat=40;crush=28;pre_model=3;pre_drive=55;tape=60;air_on=0;rev_type=2;rev_mix=14;rev_decay=0.7;dly_on=0" },
 { "FX Vocal", "Megáfono", "fx_filter=3;sat=55;dyn_char=1;comp=70;air_on=0;rev_type=2;rev_mix=10;echo=22;echo_rate=2" },
 { "FX Vocal", "Bajo el Agua", "fx_filter=4;flanger=35;chorus=40;rev_type=0;rev_mix=40;rev_decay=4;rev_tone=25;dly_mix=15" },
 { "Creative", "Formante Móvil", "retune=0;humanize=0;form_move=5;form_rate=6;chorus=15;rev_mix=22;dly_rate=3;dly_mix=15" },
 { "Creative", "Armonía Espacial", "retune=5;harm_on=1;harm1=5;harm2=7;harm_lvl=-6;harm_wid=100;pan=20;pan_rate=7;rev_type=0;rev_mix=40;rev_decay=5;dly_rate=5;dly_fb=50;dly_mix=22;duck=70" },
 { "Creative", "Demonio Grave", "retune=15;formant=-5;harm_on=1;harm1=1;harm2=0;harm_lvl=-3;harm_wid=0;pre_model=3;pre_drive=60;sat=30;flanger=18;rev_type=3;rev_mix=20" },
};
inline constexpr int kNumFactoryPresets = int(sizeof(factoryPresets) / sizeof(factoryPresets[0]));

struct Recipe { const char* name; const char* values; };
// Recetas de FX: reinician los controles creativos y aplican los suyos.
inline const Recipe fxRecipes[] = {
 { "Libre (limpiar)", "" },
 { "Adlib Lead", "doubler=30;sat=15;echo=30;echo_rate=2" },
 { "Teléfono", "fx_filter=1;sat=25" },
 { "Radio vieja", "fx_filter=2;sat=35;crush=28" },
 { "Megáfono", "fx_filter=3;sat=55" },
 { "Bajo el agua", "fx_filter=4;flanger=35;chorus=40" },
 { "Formante Move", "form_move=5;form_rate=6" },
 { "Autopan 1/4", "pan=70;pan_rate=4" },
 { "Eco Throw", "echo=55;echo_rate=3" },
 { "Chorus ancho", "chorus=55;doubler=45" },
 { "Lo-Fi roto", "crush=65;sat=30" },
 { "Voz gigante", "formant=-4;doubler=40;sat=15" },
 { "Voz ardilla", "formant=6" },
};
} // namespace cm
