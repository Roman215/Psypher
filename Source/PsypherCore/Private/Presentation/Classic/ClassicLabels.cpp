#include "Presentation/Classic/ClassicLabels.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 Usual = 0x78, Longer = 0x87;
		constexpr float ButtonAfter = 232.0f;

		/** In the letters' own code, a byte each. */
		constexpr FClassicLabels English{"%3d Chain!!", "Chain Break", "STAGE CLEAR", 1.0f, Usual,
			{"Poison Lv%d", "Freeze Lv%d", "Flame Lv%d", "Frog Lv%d", "Paralysis Lv%d", "Dizzy Lv%d", "Curse Lv%d"},
			{"Poison Recovered", "Freeze Recovered", "Flame Recovered", "Frog Recovered", "Paralysis Recovered", "Dizzy Recovered", "Curse Recovered"},
			{"Poison Resist", "Freeze Resist", "Flame Resist", "Frog Resist", "Resist", "Dizzy Resist", "Curse Resist"},
			"Tutorial", "Press", 170.0f, ButtonAfter};
		constexpr FClassicLabels French{"%3d Combo!!", "Rupture combo", "NIVEAU TERMIN\xC9", 1.0f, Usual,
			{"Poison Niv.%d", "Gel Niv.%d", "Enflamm\xE9 Niv.%d", "Grenouille Niv.%d", nullptr, "\xC9tourdi Niv.%d", "Maudit Niv.%d"},
			{"D\xE9sintoxiqu\xE9", "D\xE9gel\xE9", "Feu circonscrit", "\xC9tat normal", nullptr, "R\xE9tablissement", "Lib\xE9r\xE9"},
			{"R\xE9sistance poison", "R\xE9sistance gel", "R\xE9sistance feu", "R\xE9sistance grenouille", "Resist", "R\xE9sist. \xE9tourdi",
				"R\xE9sist. maudit"},
			"Didacticiel", "Appuyez sur", 98.0f, ButtonAfter};
		constexpr FClassicLabels German{"%3der-Kette!!", "Kette unterbrochen", "ABSCHNITT ABGESCHLOSSEN", 0.63f, Longer,
			{"Gift St.%d", "Frost St.%d", "Brand St.%d", "Frosch St.%d", nullptr, "Benommenheit St.%d", "Fluch St.%d"},
			{"Gift aufgeh.", "Frost aufgeh.", "Brand aufgeh.", "Frosch aufgeh.", nullptr, "Benommenheit aufgeh.", "Fluch aufgeh."},
			{"Gift widerst.", "Frost widerst.", "Brand widerst.", "Frosch widerst.", "Resist", "Benommenheit widerst.", "Fluch widerst."},
			"Anleitung", "dr\xFC" "cken", 164.0f, 132.0f};
		constexpr FClassicLabels Italian{"%3d Combo!!", "Combo interrotta", "SCHEMA COMPLETATO", 0.7f, Usual,
			{"Veleno Lv%d", "Ghiaccio Lv%d", "Fiamme Lv%d", "Rospo Lv%d", nullptr, "Confusione Lv%d", "Maledizione Lv%d"},
			{"Veleno curato", "Ghiaccio sciolto", "Fiamme estinte", "Rospo guarito", nullptr, "Confusione sviata", "Maledizione rotta"},
			{"Veleno: immune", "Ghiaccio: immune", "Fiamme: immune", "Rospo: immune", "Resist", "Confusione: immune", "Maledizione: immune"},
			"Tutorial", "Premi", 170.0f, ButtonAfter};
		constexpr FClassicLabels Spanish{"%3d Cadena", "Cadena rota", "NIVEL TERMINADO", 1.0f, Usual,
			{"Veneno: Niv.%d", "Congelaci\xF3n: Niv.%d", "Llamarada: Niv.%d", "Rana: Niv.%d", nullptr, "Mareo: Niv.%d", "Maldici\xF3n: Niv.%d"},
			{"Se cura de Veneno", "Se cura de Congelaci\xF3n", "Se cura de Llamarada", "Se cura de Rana", nullptr, "Se cura de Mareo", "Se cura de Maldici\xF3n"},
			{"Resiste Veneno", "Resiste Congelaci\xF3n", "Resiste Llamarada", "Resiste Rana", "Resist", "Resiste Mareo", "Resiste Maldici\xF3n"},
			"Tutorial", "Pulsa", 170.0f, ButtonAfter};
	}

	const FClassicLabels& FClassicLabels::Of(ELanguage Language)
	{
		switch (Language)
		{
		case ELanguage::French: return French;
		case ELanguage::German: return German;
		case ELanguage::Italian: return Italian;
		case ELanguage::Spanish: return Spanish;
		default: return English;
		}
	}
}
