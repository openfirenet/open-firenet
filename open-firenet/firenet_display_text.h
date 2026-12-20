// The words of the small screen, in the five languages of the page. Texts are UTF-8; the fonts hold the accents these
// languages use (see tools/gen_display_assets.py). Index = DisplayConfig::language: 0 (not chosen yet) shows English.
#pragma once
#include <cstring>

namespace firenet {
namespace screentext {

enum Word { W_STOVE, W_ROOM, W_FLAME, W_COMFORT, W_POWER, W_ADDRESS, W_SERVICE_IN, W_RUNNING, W_WIFI, W_MQTT, W_UPDATE, W_FIRMWARE,
            W_ONLINE, W_OFFLINE, W_STOVE_ERROR, W_ALERT, W_HOPPER_OPEN, W_NO_STOVE, W_NO_WIFI, W_MANUAL, W_AUTO, W_CODE, W_RUNNING_LOGS, W_PELLETS_EMPTY, W_COUNT };

// The states, by the name the bridge gives them in its API ("stove.state").
static const char* const STATE_KEYS[] = {"off", "standby", "ignition", "flame_start", "heating", "cleaning", "burn_off", "splitlog",
                                         "splitlog_check", "splitlog_refuel", "splitlog_no_refuel", "unknown"};
static constexpr int STATE_COUNT = sizeof(STATE_KEYS) / sizeof(STATE_KEYS[0]);

// Rows: en, fr, it, de, es.
static const char* const WORDS[5][W_COUNT] = {
  {"STOVE", "ROOM", "FLAME", "COMFORT", "POWER", "ADDRESS", "SERVICE IN", "RUNNING", "WI-FI", "MQTT", "UPDATE", "FIRMWARE",
   "Online", "Offline", "STOVE ERROR", "ALERT", "Hopper open", "No stove", "No Wi-Fi", "MANUAL", "AUTO", "Code", "LOG HOURS", "Pellet tank empty"},
  {"POÊLE", "PIÈCE", "FLAMME", "CONFORT", "PUISSANCE", "ADRESSE", "ENTRETIEN", "HEURES", "WI-FI", "MQTT", "MISE À JOUR", "FIRMWARE",
   "En ligne", "Hors ligne", "ERREUR", "ALERTE", "Trémie ouverte", "Pas de poêle", "Pas de Wi-Fi", "MANUEL", "AUTO", "Code", "HEURES BOIS", "Réservoir vide"},
  {"STUFA", "STANZA", "FIAMMA", "COMFORT", "POTENZA", "INDIRIZZO", "MANUTENZ.", "ORE", "WI-FI", "MQTT", "AGGIORNA", "FIRMWARE",
   "Online", "Offline", "ERRORE", "ALLARME", "Tramoggia aperta", "Nessuna stufa", "Niente Wi-Fi", "MANUALE", "AUTO", "Codice", "ORE LEGNA", "Serbatoio vuoto"},
  {"OFEN", "RAUM", "FLAMME", "KOMFORT", "LEISTUNG", "ADRESSE", "WARTUNG IN", "BETRIEB", "WLAN", "MQTT", "UPDATE", "FIRMWARE",
   "Online", "Offline", "OFENFEHLER", "ALARM", "Behälter offen", "Kein Ofen", "Kein WLAN", "MANUELL", "AUTO", "Code", "HOLZ-STD.", "Pelletbehälter leer"},
  {"ESTUFA", "SALA", "LLAMA", "CONFORT", "POTENCIA", "DIRECCIÓN", "MANTENIM.", "HORAS", "WI-FI", "MQTT", "ACTUALIZAR", "FIRMWARE",
   "Conectado", "Sin conexión", "ERROR ESTUFA", "ALERTA", "Tolva abierta", "Sin estufa", "Sin Wi-Fi", "MANUAL", "AUTO", "Código", "HORAS LEÑA", "Depósito vacío"},
};

static const char* const STATES[5][STATE_COUNT] = {
  {"Off", "Standby", "Ignition", "Flame Start", "Heating", "Grate Cleaning", "Burn Off", "Split Log", "Split Log Check", "Put On Split Logs", "Do Not Put Logs", "Unknown"},
  {"Arrêt", "Veille", "Allumage", "Démarrage flamme", "Chauffe", "Nettoyage grille", "Extinction", "Mode bûches", "Contrôle bûches", "Recharger en bûches", "Ne pas recharger", "Inconnu"},
  {"Spento", "Standby", "Accensione", "Avvio fiamma", "Riscaldamento", "Pulizia griglia", "Spegnimento", "Legna", "Controllo legna", "Aggiungere legna", "NON aggiungere legna", "Sconosciuto"},
  {"Aus", "Bereitschaft", "Zündung", "Flammenstart", "Heizen", "Rostreinigung", "Abbrand", "Scheitholz", "Scheitholz-Check", "Bitte Nachlegen", "NICHT Nachlegen", "Unbekannt"},
  {"Apagada", "En espera", "Encendido", "Inicio de llama", "Calentando", "Limpieza de parrilla", "Apagado de llama", "Leña", "Control de leña", "Añadir leña", "NO añadir leña", "Desconocido"},
};

// The errors and warnings, by the keys of firenet_stove_faults.h, in short words that fit the alert screen. "lid_open"
// and "no_pellets" use W_HOPPER_OPEN and W_PELLETS_EMPTY.
static const char* const FAULT_KEYS[] = {"display_communication", "overheated", "not_in_position", "flue_fan", "low_pressure", "pressure_sensor", "air_flaps", "insertion_motor", "discharge_motor", "flaps", "flame_sensor", "grate", "lid_or_door_open", "door_open", "not_ignited", "combustion_sensor", "room_sensor", "air_flaps_communication", "insertion_motor_communication", "discharge_motor_communication", "insertion_motor_blocked", "discharge_motor_blocked", "flue_gas_flap", "flaps_open", "air_flaps_calibrating", "room_sensor_lost"};
static constexpr int FAULT_COUNT = sizeof(FAULT_KEYS) / sizeof(FAULT_KEYS[0]);
static const char* const FAULTS[5][FAULT_COUNT] = {
  {"Touch display not answering", "Stove overheated", "Stove not in position", "Flue fan defect", "Not enough low pressure", "Pressure sensor defect", "Air flaps defect", "Insertion motor defect", "Auger motor defect", "Flap fault", "Flame sensor defect", "Grate defect", "Lid or door open", "Door open", "Not ignited", "Combustion sensor defect", "Room sensor fault", "No link to air flaps", "No link to insertion motor", "No link to auger motor", "Insertion motor blocked", "Auger motor blocked", "Flue gas flap open", "Flap open", "Air flaps calibrating", "Room sensor lost"},
  {"Écran tactile sans réponse", "Poêle en surchauffe", "Poêle pas en position", "Ventilateur fumées défectueux", "Dépression insuffisante", "Capteur de pression défectueux", "Volets d'air défectueux", "Moteur d'insertion défectueux", "Moteur de vis défectueux", "Défaut de clapet", "Sonde de flamme défectueuse", "Grille défectueuse", "Trappe ou porte ouverte", "Porte ouverte", "Pas d'allumage", "Sonde de combustion défectueuse", "Défaut sonde d'ambiance", "Pas de liaison volets d'air", "Pas de liaison moteur d'insertion", "Pas de liaison moteur de vis", "Moteur d'insertion bloqué", "Moteur de vis bloqué", "Clapet des fumées ouvert", "Clapet ouvert", "Étalonnage volets d'air", "Sonde d'ambiance perdue"},
  {"Display touch non risponde", "Stufa surriscaldata", "Stufa non in posizione", "Estrattore fumi difettoso", "Depressione insufficiente", "Sensore pressione difettoso", "Serrande aria difettose", "Motore inserimento difettoso", "Motore coclea difettoso", "Guasto serranda", "Sensore fiamma difettoso", "Griglia difettosa", "Coperchio o porta aperti", "Porta aperta", "Mancata accensione", "Sensore combustione difettoso", "Guasto sensore ambiente", "Nessun collegamento serrande", "Motore inserimento scollegato", "Motore coclea scollegato", "Motore inserimento bloccato", "Motore coclea bloccato", "Serranda fumi aperta", "Serranda aperta", "Calibrazione serrande", "Sensore ambiente perso"},
  {"Touch-Display antwortet nicht", "Ofen überhitzt", "Ofen nicht in Position", "Rauchsauger defekt", "Zu wenig Unterdruck", "Drucksensor defekt", "Luftklappen defekt", "Einschub defekt", "Schnecke defekt", "Klappe gestört", "Flammfühler defekt", "Rost defekt", "Deckel oder Tür offen", "Tür offen", "Nicht gezündet", "Fühler Brennraum defekt", "Störung Raumfühler", "Keine Verbindung Luftklappen", "Keine Verbindung Einschub", "Keine Verbindung Schnecke", "Einschub blockiert", "Schnecke blockiert", "Abgasklappe offen", "Klappe offen", "Luftklappen kalibrieren", "Raumfühler verloren"},
  {"Pantalla táctil sin respuesta", "Estufa recalentada", "Estufa fuera de posición", "Ventilador humos defectuoso", "Depresión insuficiente", "Sensor de presión defectuoso", "Aletas de aire defectuosas", "Motor de inserción defectuoso", "Motor del sinfín defectuoso", "Fallo de compuerta", "Sensor de llama defectuoso", "Parrilla defectuosa", "Tapa o puerta abierta", "Puerta abierta", "No se ha encendido", "Sensor de combustión defectuoso", "Fallo sensor de ambiente", "Sin enlace con aletas", "Sin enlace con motor de inserción", "Sin enlace con motor del sinfín", "Motor de inserción bloqueado", "Motor del sinfín bloqueado", "Compuerta de humos abierta", "Compuerta abierta", "Calibrando aletas", "Sensor de ambiente perdido"},
};

// language: 0 not chosen (English), 1 en, 2 fr, 3 it, 4 de, 5 es.
inline int row(int language) { return language >= 2 && language <= 5 ? language - 1 : 0; }
inline const char* word(int language, Word w) { return WORDS[row(language)][w]; }
// The state's text in the language, or `fallback` when the key is unknown (a state a later firmware adds).
inline const char* stateName(int language, const char* key, const char* fallback) {
  for (int i = 0; i < STATE_COUNT; i++) if (strcmp(key, STATE_KEYS[i]) == 0) return STATES[row(language)][i];
  return fallback;
}

// The fault's text in the language; nullptr for a key it does not know ("other").
inline const char* faultName(int language, const char* key) {
  if (!key) return nullptr;
  if (strcmp(key, "lid_open") == 0) return word(language, W_HOPPER_OPEN);
  if (strcmp(key, "no_pellets") == 0) return word(language, W_PELLETS_EMPTY);
  for (int i = 0; i < FAULT_COUNT; i++) if (strcmp(key, FAULT_KEYS[i]) == 0) return FAULTS[row(language)][i];
  return nullptr;
}

}  // namespace screentext
}  // namespace firenet
