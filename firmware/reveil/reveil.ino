// Réveil enfants — v19
// v19 : redémarrage d'entretien une fois par jour vers 14 h (LED éteinte, pas de sieste, pas de téléphone
//       connecté), en gardant l'heure : un éventuel blocage du Bluetooth ne dure jamais plus d'un jour.
//       Journal : le relevé horaire (Q) indique le nombre de connexions de l'heure écoulée.
// v18 : protection batterie : sous 3,40 V, LED éteinte et veille profonde (contrôle toutes les 15 min,
//       reprise au-dessus de 3,60 V, par exemple une fois en charge) : plus de redémarrages en boucle.
//       Journal : relevé toutes les heures, 240 lignes (10 jours) ; les démarrages identiques à la suite
//       tiennent sur une ligne avec un compteur. Mode mesure de consommation (pm) retiré.
// v17 : journal de diagnostic gardé en mémoire (survit aux coupures) : tension toutes les 6 h,
//       redémarrages (avec leur cause), passages en mode « USB branché, sans veille », connexions longues.
//       Lecture par la 4e caractéristique (JOURNAL_UUID), page choisie par jp=0..2.
// v16 : le programme se déclare « valide » au démarrage. Sans cela, le chargeur de démarrage (qui a la
//       protection anti-retour activée) revenait à l'ancienne version au redémarrage suivant.
// v15 : identique à la v14 (numéro avancé pour pouvoir l'installer sans fil après un retour par câble).
// v14 : pendant une connexion, la radio ne dort plus (connexion stable malgré l'horloge interne moins précise) ;
//       la veille reprend dès la déconnexion. Étalonnage plus long de l'horloge interne.
// v13 : horloge de veille du Bluetooth = oscillateur interne (le quartz principal s'éteint en veille).
// v12 : deux plages horaires « Bluetooth coupé » réglables (b1 / b2 = actif,début,fin en minutes, 12 h au plus),
//       déconnexion automatique d'un téléphone inactif depuis 3 minutes.
// v11 : économie d'énergie. Compilé avec ESP-IDF (dossier firmware-idf) : veille légère automatique,
//       radio Bluetooth en veille entre les annonces, LED pilotée pour rester allumée pendant la veille,
//       annonces Bluetooth toutes les 1 à 1,25 s, boucle au repos quand la LED ne change pas.
//       Compilé avec l'Arduino IDE (secours par USB), le programme marche comme avant, sans veille.
// v10 : mode mesure de consommation (pm=e|r|o|v : état imposé 3 min, même après déconnexion ; pm=0 : arrêt).
// v9 : nom propre à chaque réveil et étalonnage de la batterie propre à chaque carte, réglables depuis la page
//      (gardés en mémoire : un seul programme pour tous les réveils).
// v8 : test de la compilation automatique par GitHub (aucun changement de fonctionnement).
// v7 : étalonnage de la batterie retiré (la mesure brute était juste : 3,745 V lus pour 3,73 V réels).
// v6 : mesure de batterie étalonnée (3,91 V lus pour 3,79 V réels), un peu moins de vert dans le jaune.
// v5 : curseur de teinte recalibré (100 = vrai jaune : le vert de la LED est bien plus lumineux que le rouge).
// v3 : heure d'été/hiver automatique, réveil semaine / week-end, mode sieste.
// v4 : mesure de la batterie (D0, pont 220k/220k), alerte batterie faible le matin,
//      mise à jour sans fil par Bluetooth, publicité Bluetooth plus économe.
// Menu Outils > Partition Scheme : « Minimal SPIFFS (1.9MB APP with OTA) » (place pour deux programmes).
// Carte : Seeed XIAO ESP32-C3
// Câblage (LED à cathode commune) :
//   D3 (GPIO5) -- 330 ohm -- R
//   D2 (GPIO4) -- 100 ohm -- G
//   D1 (GPIO3) -- 100 ohm -- B
//   GND -------------------- cathode (patte la plus longue)
//
// Fonctionnement normal (le "jour du réveil" est demain si on a passé
// l'heure du coucher, sinon aujourd'hui ; samedi/dimanche = week-end) :
//   coucher -> (réveil - durée orange) : rouge
//   (réveil - durée orange) -> réveil  : orange
//   réveil -> (réveil + durée vert)     : vert
//   le reste de la journée              : éteint
// Sieste : rouge, orange les 10 dernières minutes, puis vert 30 min.
//          Bouton d'arrêt : pendant le rouge -> orange 5 min puis vert ;
//          pendant l'orange -> vert tout de suite ; pendant le vert -> fin.
// Heure inconnue (après coupure de courant) : flash bleu toutes les 5 s.
// Batterie faible (< 3,70 V, environ 15 %) : pendant le vert du matin, bref éclair orange toutes les 3 s.
// Mise à jour en cours : bleu doux.
//
// Protocole Bluetooth (une caractéristique, texte, une paire "cle=valeur" par écriture) :
//   t  = heure universelle (UTC), secondes depuis 1970
//   z  = fuseau, partie fixe POSIX (ex. "STD-1DST")
//   zs = règle de début d'heure d'été (ex. "M3.5.0"), vide si aucune
//   ze = règle de fin d'heure d'été (ex. "M10.5.0/3"), vide si aucune
//   c  = coucher (min depuis minuit)
//   rs = réveil semaine (min)        rw = réveil week-end (min)
//   o  = durée orange (min)          v  = durée vert (min)
//   lr / lo / lv = luminosité rouge / orange / vert (0..100)
//   to = teinte de l'orange (part de vert, 0..100)
//   n  = sieste : durée en minutes ; 0 = étape suivante (rouge -> orange 5 min -> vert -> fin)
//   p  = aperçu 5 s : r, o, v ou 0
//   s  = 1 : enregistre les réglages
//   u  = mise à jour : taille du fichier (début), "fin" (vérifie et redémarre), "annule"
//        les données du programme s'écrivent sur la 2e caractéristique (OTA_UUID)
// Lecture : "t,c,rs,rw,o,v,lr,lo,lv,etat,to,sieste,version,mv,bas,maj,recu"
//   (sieste = secondes restantes avant la fin, négatif pendant le vert, 0 = pas de sieste ;
//    mv = tension batterie en millivolts ; bas = 1 si batterie faible ;
//    maj = 0 rien, 1 en cours, 2 réussie, -1 erreur ; recu = octets reçus)

#include <BLEDevice.h>
#include <BLEServer.h>
#include <Preferences.h>
#include <Update.h>
#include "esp_ota_ops.h"
#include "esp_sleep.h"
#if CONFIG_PM_ENABLE
#include "esp_pm.h"
#include "driver/ledc.h"
#include "driver/usb_serial_jtag.h"
#include "esp_bt.h"
#define ECONOMIE 1          // compilation ESP-IDF avec gestion d'énergie
#else
#define ECONOMIE 0          // compilation Arduino standard : pas de veille
#endif
#include <sys/time.h>
#include <time.h>

const int PIN_R = 5;  // D3
const int PIN_G = 4;  // D2
const int PIN_B = 3;  // D1
const int PIN_BAT = 2;  // D0 (A0) : milieu du pont 220k / 220k depuis BAT+
const int VERSION = 19;
float batEtalon = 1.0f;          // correction propre à chaque carte (réglée depuis la page, 1 = mesure brute)
char nomReveil[24] = "Reveil enfants";   // nom Bluetooth, propre à chaque réveil
char adresse[12] = "";                    // fin de l'adresse Bluetooth, pour reconnaître les cartes
const float VERT_MAX_ORANGE = 0.4f;   // part de vert (en courant) quand le curseur de teinte est à 100
const int BAT_BAS_MV = 3700, BAT_OK_MV = 3800, BAT_ABSENTE_MV = 3000;
const int BAT_COUPURE_MV = 3400;    // en dessous : veille profonde pour protéger la batterie
const int BAT_REPRISE_MV = 3600;    // au réveil de cette veille, il faut au moins cette tension pour repartir
const int BAT_PRESENTE_MV = 1500;   // en dessous : pas de batterie (alimentation USB seule), pas de protection
const uint64_t VEILLE_VIDE_US = 15ULL * 60ULL * 1000000ULL;

const int PWM_BITS = 12;
const int PWM_MAX = 4095;

const int SIESTE_ORANGE_MIN = 10;
const int SIESTE_VERT_MIN = 30;
const int SIESTE_ARRET_ORANGE_MIN = 5;  // orange après un arrêt pendant le rouge

#define SERVICE_UUID "6f1c0001-3b7a-4c55-9a2e-7d1e5a0c0001"
#define CHAR_UUID    "6f1c0002-3b7a-4c55-9a2e-7d1e5a0c0001"
#define OTA_UUID     "6f1c0003-3b7a-4c55-9a2e-7d1e5a0c0001"
#define JOURNAL_UUID "6f1c0004-3b7a-4c55-9a2e-7d1e5a0c0001"

struct Config {
  uint16_t coucher = 19 * 60 + 30;
  uint16_t reveilSemaine = 7 * 60;
  uint16_t reveilWeekend = 7 * 60 + 45;
  uint16_t dureeOrange = 30;
  uint16_t dureeVert = 60;
  uint8_t lumRouge = 5;
  uint8_t lumOrange = 15;
  uint8_t lumVert = 30;
  uint8_t teinteOrange = 35;   // part de vert dans l'orange, en % du rouge
  char tzBase[24] = "CET-1CEST";   // Europe/Zurich par défaut
  char tzDebut[20] = "M3.5.0";
  char tzFin[20] = "M10.5.0/3";
} cfg;

enum Etat { ETEINT, ROUGE, ORANGE, VERT, INCONNU, MAJ };

Preferences prefs;

// ---------- Journal de diagnostic ----------
// ev : R redémarrage (info 100 = entretien quotidien), P relevé horaire (v18), Q relevé horaire avec connexions (nb), U/u USB, L connexion longue, B batterie vide (veille profonde)
// nb : nombre d'événements identiques regroupés sur la ligne (démarrages en boucle)
struct Entree { uint32_t t; uint16_t mv; char ev; uint8_t info; uint16_t nb; };
const int NB_JOURNAL = 240, PAR_PAGE = 16;
const unsigned long JOURNAL_MS = 3600UL * 1000UL;
Entree journal[NB_JOURNAL];
uint16_t journalPos = 0, journalNb = 0;
int pageJournal = 0;
unsigned long prochainJournal = 0;
uint16_t changementsUsb = 0;          // passages USB depuis le dernier relevé
uint16_t connexionsHeure = 0;         // connexions de téléphone depuis le dernier relevé
unsigned long debutConnexion = 0;
BLECharacteristic* carac = nullptr;
int apercu = -1;
unsigned long finApercu = 0;
time_t siesteFin = 0;  // 0 = pas de sieste
float actuel[3] = {0, 0, 0};

// batterie
float batMv = 0;          // tension filtrée
bool batBasse = false;
unsigned long prochaineMesure = 0;

// mise à jour sans fil
volatile int majEtat = 0;     // 0 rien, 1 en cours, 2 réussie, -1 erreur
volatile size_t majRecu = 0;
size_t majTaille = 0;
unsigned long redemarrage = 0;

// Bluetooth : plages de coupure et connexion
struct Plage { uint8_t actif; uint16_t debut, fin; };
Plage plages[2] = {{0, 23 * 60, 5 * 60}, {0, 9 * 60, 16 * 60}};
volatile bool connecte = false;
volatile unsigned long derniereAction = 0;   // dernière écriture du téléphone (millis)
bool btCoupe = false;
const unsigned long INACTIVITE_MS = 180000UL;  // 3 min sans action : on déconnecte le téléphone
BLEServer* serveur = nullptr;


// ---------- Heure et fuseau ----------

void appliquerFuseau() {
  String tz = cfg.tzBase;
  if (strlen(cfg.tzDebut) && strlen(cfg.tzFin)) {
    tz += ","; tz += cfg.tzDebut; tz += ","; tz += cfg.tzFin;
  }
  setenv("TZ", tz.c_str(), 1);
  tzset();
  Serial.println("Fuseau : " + tz);
}

bool heureConnue() { return time(nullptr) > 1700000000; }

// heure gardée pendant un redémarrage logiciel (mise à jour, changement de nom) : plus de clignotement bleu
RTC_NOINIT_ATTR uint32_t rtcMagie;
RTC_NOINIT_ATTR uint32_t rtcHeure;
const uint32_t RTC_MAGIE = 0x52455639;
const uint32_t RTC_MAGIE_ENTRETIEN = 0x5245564E;   // même chose, pour le redémarrage d'entretien quotidien
void redemarrerEnGardantLHeure(bool entretien) {
  rtcHeure = (uint32_t)time(nullptr);
  rtcMagie = heureConnue() ? (entretien ? RTC_MAGIE_ENTRETIEN : RTC_MAGIE) : 0;
  ESP.restart();
}

int mod1440(int x) { return ((x % 1440) + 1440) % 1440; }

bool dans(int m, int a, int b) {  // m dans [a, b[ en gérant minuit
  a = mod1440(a);
  b = mod1440(b);
  if (a == b) return false;
  if (a < b) return m >= a && m < b;
  return m >= a || m < b;
}

Etat etatSieste() {
  long reste = (long)(siesteFin - time(nullptr));
  if (reste > SIESTE_ORANGE_MIN * 60L) return ROUGE;
  if (reste > 0) return ORANGE;
  if (reste > -SIESTE_VERT_MIN * 60L) return VERT;
  siesteFin = 0;  // sieste terminée
  return ETEINT;
}

Etat etatCourant() {
  if (majEtat == 1) return MAJ;
  if (apercu >= 0 && millis() < finApercu) return (Etat)apercu;
  apercu = -1;
  if (siesteFin) {
    Etat e = etatSieste();
    if (siesteFin) return e;
  }
  if (!heureConnue()) return INCONNU;

  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);  // heure locale, été/hiver compris
  int m = tm.tm_hour * 60 + tm.tm_min;

  // jour du prochain réveil : demain si on a dépassé le coucher
  int jour = (m >= cfg.coucher) ? (tm.tm_wday + 1) % 7 : tm.tm_wday;
  bool weekend = (jour == 0 || jour == 6);
  int w = weekend ? cfg.reveilWeekend : cfg.reveilSemaine;

  if (dans(m, w, w + cfg.dureeVert)) return VERT;
  if (dans(m, w - cfg.dureeOrange, w)) return ORANGE;
  if (dans(m, cfg.coucher, w - cfg.dureeOrange)) return ROUGE;
  return ETEINT;
}

// ---------- Batterie ----------

void mesurerBatterie() {
  uint32_t somme = 0;
  for (int i = 0; i < 16; i++) somme += analogReadMilliVolts(PIN_BAT);
  float mv = somme / 16.0f * 2.0f * batEtalon;      // pont diviseur par 2, puis étalonnage de la carte
  batMv = (batMv == 0) ? mv : batMv + (mv - batMv) * 0.2f;
  if (batMv < BAT_ABSENTE_MV) batBasse = false;     // pas de batterie (ou mesure impossible)
  else if (batMv < BAT_BAS_MV) batBasse = true;
  else if (batMv > BAT_OK_MV) batBasse = false;     // hystérésis : il faut remonter à 3,80 V
}

// ---------- Mémoire ----------

void copier(char* dest, size_t taille, const String& val) {
  strncpy(dest, val.c_str(), taille - 1);
  dest[taille - 1] = 0;
}


void charger() {
  prefs.begin("reveil", false);
  if (prefs.getBytesLength("cfg3") == sizeof(cfg)) {
    prefs.getBytes("cfg3", &cfg, sizeof(cfg));
  }
  batEtalon = prefs.getFloat("etal", 1.0f);
  if (batEtalon < 0.8f || batEtalon > 1.2f) batEtalon = 1.0f;
  if (prefs.getBytesLength("btc") == sizeof(plages)) prefs.getBytes("btc", plages, sizeof(plages));
  String n = prefs.getString("nom", "");
  if (n.length()) copier(nomReveil, sizeof(nomReveil), n);
  if (prefs.isKey("jrnl")) prefs.remove("jrnl");     // ancien journal (v17) : autre format
  if (prefs.getBytesLength("jrn2") == sizeof(journal)) {
    prefs.getBytes("jrn2", journal, sizeof(journal));
    journalPos = prefs.getUShort("jpos", 0) % NB_JOURNAL;
    journalNb = min((int)prefs.getUShort("jnb", 0), NB_JOURNAL);
  }
}

bool heureConnue();
void journaliser(char ev, uint8_t info, uint16_t nb) {
  // démarrage identique au précédent (boucle de redémarrages) : on compte sur la même ligne
  if (journalNb && ev == 'R') {
    Entree& d = journal[(journalPos - 1 + NB_JOURNAL) % NB_JOURNAL];
    if (d.ev == 'R' && d.info == info) {
      if (d.nb < 65535) d.nb++;
      d.mv = (uint16_t)batMv;
      prefs.putBytes("jrn2", journal, sizeof(journal));
      return;
    }
  }
  Entree& e = journal[journalPos];
  e.t = heureConnue() ? (uint32_t)time(nullptr) : 0;
  e.mv = (uint16_t)batMv;
  e.ev = ev;
  e.info = info;
  e.nb = nb;
  journalPos = (journalPos + 1) % NB_JOURNAL;
  if (journalNb < NB_JOURNAL) journalNb++;
  prefs.putBytes("jrn2", journal, sizeof(journal));
  prefs.putUShort("jpos", journalPos);
  prefs.putUShort("jnb", journalNb);
}

// texte d'une page du journal, plus récent d'abord : "D,marche_s,cause,usb,nb|t,mv,ev,info,nb;..."
String texteJournal(int page) {
  String s = "D," + String(millis() / 1000) + "," + String((int)esp_reset_reason()) + ",";
#if CONFIG_PM_ENABLE
  extern bool verrouPris;
  s += verrouPris ? "1" : "0";
#else
  s += "0";
#endif
  s += "," + String(journalNb) + "|";
  for (int k = page * PAR_PAGE; k < min((int)journalNb, (page + 1) * PAR_PAGE); k++) {
    const Entree& e = journal[(journalPos - 1 - k + 2 * NB_JOURNAL) % NB_JOURNAL];
    s += String(e.t) + "," + String(e.mv) + "," + String(e.ev) + "," + String(e.info) + "," + String(e.nb) + ";";
  }
  return s;
}

void enregistrer() {
  prefs.putBytes("cfg3", &cfg, sizeof(cfg));
  Serial.println("Réglages enregistrés");
}

// ---------- Bluetooth ----------

bool dansPlageCoupure() {
  if (!heureConnue()) return false;       // heure inconnue : le Bluetooth reste actif pour la recevoir
  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);
  int m = tm.tm_hour * 60 + tm.tm_min;
  for (auto& p : plages) if (p.actif && dans(m, p.debut, p.fin)) return true;
  return false;
}

void gererBluetooth() {
  // téléphone oublié connecté : on le déconnecte après 3 minutes sans action (pas pendant une mise à jour)
  if (connecte && majEtat != 1 && millis() - derniereAction > INACTIVITE_MS && serveur) {
    Serial.println("Téléphone inactif : déconnexion");
    serveur->disconnect(serveur->getConnId());
    derniereAction = millis();
  }
  // plages « Bluetooth coupé » : plus d'annonces, la puce dort davantage
  bool coupe = dansPlageCoupure() && !connecte && majEtat != 1;
  if (coupe != btCoupe) {
    btCoupe = coupe;
    if (coupe) { BLEDevice::stopAdvertising(); Serial.println("Bluetooth coupé (plage horaire)"); }
    else { BLEDevice::startAdvertising(); Serial.println("Bluetooth de retour"); }
  }
}

String statut() {
  long sieste = siesteFin ? (long)(siesteFin - time(nullptr)) : 0;
  char buf[240];
  snprintf(buf, sizeof(buf), "%lu,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%ld,%d,%d,%d,%d,%u,%d,%u,%u,%u,%u,%u,%u,%d,%s,%s",
           (unsigned long)time(nullptr), cfg.coucher, cfg.reveilSemaine,
           cfg.reveilWeekend, cfg.dureeOrange, cfg.dureeVert, cfg.lumRouge,
           cfg.lumOrange, cfg.lumVert, (int)etatCourant(), cfg.teinteOrange,
           sieste, VERSION, (int)batMv, batBasse ? 1 : 0, (int)majEtat, (unsigned)majRecu,
           (int)lroundf(batEtalon * 1000),
           plages[0].actif, plages[0].debut, plages[0].fin, plages[1].actif, plages[1].debut, plages[1].fin,
           btCoupe ? 1 : 0, adresse, nomReveil);
  return String(buf);
}

void appliquer(const String& cle, const String& val) {
  derniereAction = millis();
  long n = val.toInt();
  if (cle == "t") {
    struct timeval tv = {(time_t)n, 0};
    settimeofday(&tv, nullptr);
    Serial.println("Heure synchronisée");
  }
  else if (cle == "z")  { copier(cfg.tzBase, sizeof(cfg.tzBase), val); appliquerFuseau(); }
  else if (cle == "zs") { copier(cfg.tzDebut, sizeof(cfg.tzDebut), val); appliquerFuseau(); }
  else if (cle == "ze") { copier(cfg.tzFin, sizeof(cfg.tzFin), val); appliquerFuseau(); }
  else if (cle == "c")  cfg.coucher = mod1440(n);
  else if (cle == "rs") cfg.reveilSemaine = mod1440(n);
  else if (cle == "rw") cfg.reveilWeekend = mod1440(n);
  else if (cle == "o")  cfg.dureeOrange = constrain(n, 0, 180);
  else if (cle == "v")  cfg.dureeVert = constrain(n, 0, 600);
  else if (cle == "lr") cfg.lumRouge = constrain(n, 0, 100);
  else if (cle == "lo") cfg.lumOrange = constrain(n, 0, 100);
  else if (cle == "lv") cfg.lumVert = constrain(n, 0, 100);
  else if (cle == "to") cfg.teinteOrange = constrain(n, 0, 100);
  else if (cle == "n") {
    time_t maintenant = time(nullptr);
    if (n > 0) {
      siesteFin = maintenant + constrain(n, 1, 300) * 60;
      Serial.println("Sieste démarrée");
    } else if (siesteFin && siesteFin - maintenant > SIESTE_ORANGE_MIN * 60L) {
      siesteFin = maintenant + SIESTE_ARRET_ORANGE_MIN * 60;  // pendant le rouge : orange 5 min
      Serial.println("Sieste arrêtée, orange 5 min");
    } else if (siesteFin && siesteFin > maintenant) {
      siesteFin = maintenant - 1;  // pendant l'orange : vert tout de suite
      Serial.println("Passage au vert");
    } else {
      siesteFin = 0;               // arrêt pendant le vert : fin de la sieste
      Serial.println("Sieste terminée");
    }
  }
  else if (cle == "s") enregistrer();
  else if (cle == "nm") {                 // nouveau nom : lettres, chiffres, espaces et - _ . ' seulement
    String n;
    for (size_t i = 0; i < val.length() && n.length() < 20; i++) {
      char ch = val[i];
      if (isalnum((unsigned char)ch) || ch == ' ' || ch == '-' || ch == '_' || ch == '.' || ch == '\'') n += ch;
    }
    n.trim();
    if (n.length() == 0) n = "Reveil enfants";
    copier(nomReveil, sizeof(nomReveil), n);
    prefs.putString("nom", n);
    redemarrage = millis() + 1500;            // redémarre pour s'annoncer sous ce nom (l'heure est gardée)
    Serial.printf("Nouveau nom : %s\n", nomReveil);
  }
  else if (cle == "b1" || cle == "b2") {   // plage « Bluetooth coupé » : actif,début,fin (minutes)
    Plage& p = plages[cle == "b1" ? 0 : 1];
    int v1 = val.indexOf(','), v2 = val.indexOf(',', v1 + 1);
    if (v1 > 0 && v2 > v1) {
      p.actif = val.substring(0, v1).toInt() ? 1 : 0;
      p.debut = mod1440(val.substring(v1 + 1, v2).toInt());
      p.fin = mod1440(val.substring(v2 + 1).toInt());
      if (mod1440(p.fin - p.debut) > 720 || p.fin == p.debut) p.actif = 0;   // 12 h au plus
      prefs.putBytes("btc", plages, sizeof(plages));
    }
  }
  else if (cle == "et") {                 // étalonnage : tension réelle mesurée au multimètre, en mV (0 = remise à zéro)
    float brut = batMv / batEtalon;
    if (n <= 0 || brut < BAT_ABSENTE_MV) batEtalon = 1.0f;
    else batEtalon = constrain(n / brut, 0.8f, 1.2f);
    batMv = brut * batEtalon;
    prefs.putFloat("etal", batEtalon);
    Serial.printf("Étalonnage batterie : x%.4f\n", batEtalon);
  }
  else if (cle == "u") {
    if (val == "fin") {
      if (majEtat == 1 && majRecu == majTaille && Update.end(true)) {
        majEtat = 2;
        redemarrage = millis() + 1500;      // laisse le temps au téléphone de lire le résultat
        Serial.println("Mise à jour réussie, redémarrage");
      } else {
        Update.abort();
        majEtat = -1;
        Serial.printf("Mise à jour refusée (%u / %u octets) : %s\n", (unsigned)majRecu, (unsigned)majTaille, Update.errorString());
      }
    } else if (val == "annule") {
      Update.abort();
      majEtat = 0;
    } else if (n > 0) {
      if (Update.isRunning()) Update.abort();
      majRecu = 0;
      majTaille = n;
      majEtat = Update.begin(n) ? 1 : -1;
      Serial.printf("Mise à jour : %ld octets, %s\n", n, majEtat == 1 ? "début" : Update.errorString());
    }
  }
  else if (cle == "p") {
    apercu = (val == "r") ? ROUGE : (val == "o") ? ORANGE : (val == "v") ? VERT : -1;
    finApercu = millis() + 5000;
  }
  else if (cle == "jp") pageJournal = constrain((int)n, 0, NB_JOURNAL / PAR_PAGE - 1);
}

class CaracCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    String v = c->getValue();
    int start = 0;
    while (start < (int)v.length()) {  // accepte aussi "a=1;b=2"
      int fin = v.indexOf(';', start);
      if (fin < 0) fin = v.length();
      String paire = v.substring(start, fin);
      int eg = paire.indexOf('=');
      if (eg > 0) appliquer(paire.substring(0, eg), paire.substring(eg + 1));
      start = fin + 1;
    }
  }
  void onRead(BLECharacteristic* c) override { c->setValue(statut().c_str()); }
};

class MajCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    if (majEtat != 1) return;
    size_t n = c->getLength();
    if (majRecu + n > majTaille || Update.write(c->getData(), n) != n) {
      Update.abort();
      majEtat = -1;
      Serial.println("Mise à jour : erreur d'écriture");
      return;
    }
    majRecu += n;
    derniereAction = millis();
  }
};

class JournalCallbacks : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic* c) override { c->setValue(texteJournal(pageJournal).c_str()); }
};

class ServeurCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* s) override {
    connecte = true;
    if (connexionsHeure < 65535) connexionsHeure++;
    derniereAction = millis();
    debutConnexion = millis();
#if ECONOMIE
    esp_bt_sleep_disable();             // connexion : radio éveillée, rythme tenu par le quartz
#endif
    Serial.println("Téléphone connecté");
  }
  void onDisconnect(BLEServer* s) override {
    connecte = false;
    if (millis() - debutConnexion > 600000UL) journaliser('L', (uint8_t)min(255UL, (millis() - debutConnexion) / 60000UL), 1);
#if ECONOMIE
    esp_bt_sleep_enable();              // retour à la veille entre les annonces
#endif
    Serial.println("Téléphone déconnecté");
    if (majEtat == 1) { Update.abort(); majEtat = -1; }   // transfert interrompu : on garde l'ancien programme
    if (!btCoupe) BLEDevice::startAdvertising();
  }
};

// ---------- LED ----------

// LED : avec la gestion d'énergie, la PWM tourne sur l'horloge interne RC_FAST et reste active
// pendant la veille légère (sinon la LED s'éteindrait à chaque sommeil de la puce).
void initLed() {
  int pins[3] = {PIN_R, PIN_G, PIN_B};
#if ECONOMIE
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.duty_resolution = LEDC_TIMER_12_BIT;
  t.timer_num = LEDC_TIMER_0;
  t.freq_hz = 1000;
  t.clk_cfg = LEDC_USE_RC_FAST_CLK;
  ledc_timer_config(&t);
  for (int i = 0; i < 3; i++) {
    ledc_channel_config_t c = {};
    c.gpio_num = pins[i];
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = (ledc_channel_t)i;
    c.timer_sel = LEDC_TIMER_0;
    c.duty = 0;
    c.hpoint = 0;
    c.sleep_mode = LEDC_SLEEP_MODE_KEEP_ALIVE;
    ledc_channel_config(&c);
  }
#else
  for (int i = 0; i < 3; i++) ledcAttach(pins[i], 5000, PWM_BITS);
#endif
}

int dutyActuel[3] = {-1, -1, -1};
void ecrireLed(float r, float g, float b) {
  float v[3] = {r, g, b};
  int pins[3] = {PIN_R, PIN_G, PIN_B};
  for (int i = 0; i < 3; i++) {
    int duty = (int)(v[i] * v[i] * PWM_MAX + 0.5f);  // courbe quadratique
    if (v[i] > 0.001f && duty < 1) duty = 1;
    if (duty == dutyActuel[i]) continue;              // rien à changer : on laisse la puce dormir
    dutyActuel[i] = duty;
#if ECONOMIE
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i);
#else
    ledcWrite(pins[i], duty);
#endif
  }
}

// Gestion d'énergie : veille légère automatique, sauf quand l'USB est branché à un ordinateur
// (pour garder le port série et le téléversement par câble).
#if ECONOMIE
esp_pm_lock_handle_t verrouUsb = nullptr;
bool verrouPris = false;
void initEnergie() {
  esp_pm_config_t pm = {};
  pm.max_freq_mhz = 80;
  pm.min_freq_mhz = 40;
  pm.light_sleep_enable = true;
  esp_err_t err = esp_pm_configure(&pm);
  Serial.printf("Gestion d'énergie : %s\n", esp_err_to_name(err));
  esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "usb", &verrouUsb);
}
unsigned long dernierJournalUsb = 0;
void surveillerUsb() {
  bool usb = usb_serial_jtag_is_connected();
  bool avant = verrouPris;
  if (usb && !verrouPris) { esp_pm_lock_acquire(verrouUsb); verrouPris = true; }
  if (!usb && verrouPris) { esp_pm_lock_release(verrouUsb); verrouPris = false; }
  if (verrouPris != avant) {
    if (changementsUsb < 65535) changementsUsb++;
    // au plus une ligne par heure dans le journal (le compteur garde le total)
    if (dernierJournalUsb == 0 || millis() - dernierJournalUsb > 3600000UL) {
      journaliser(verrouPris ? 'U' : 'u', 0, 1);
      dernierJournalUsb = millis();
    }
  }
}
#else
void initEnergie() {}
void surveillerUsb() {}
#endif

void cible(Etat e, float out[3]) {
  out[0] = out[1] = out[2] = 0;
  switch (e) {
    case ROUGE: out[0] = cfg.lumRouge / 100.0f; break;
    case ORANGE: {
      float l = cfg.lumOrange / 100.0f;
      out[0] = l;
      // racine carrée : après la courbe quadratique de ecrireLed, le vert vaut
      // teinteOrange % de VERT_MAX_ORANGE fois le rouge (0 = rouge pur, 100 = jaune)
      out[1] = l * sqrtf(cfg.teinteOrange / 100.0f * VERT_MAX_ORANGE);
      break;
    }
    case VERT:
      if (batBasse && (millis() % 3000) < 300) {     // batterie faible : éclair orange
        float l = cfg.lumVert / 100.0f;
        out[0] = l; out[1] = l * sqrtf(cfg.teinteOrange / 100.0f * VERT_MAX_ORANGE);
      } else out[1] = cfg.lumVert / 100.0f;
      break;
    case MAJ: out[2] = 0.12f; break;
    case INCONNU: out[2] = ((millis() / 250) % 20 == 0) ? 0.15f : 0; break;
    default: break;
  }
}

// ---------- Protection de la batterie ----------

// Batterie vide : LED éteinte, Bluetooth coupé, veille profonde (quelques dizaines de µA).
// La puce se réveille toutes les 15 min pour revérifier (setup) et repart quand la batterie est rechargée.
void dormirBatterieVide(bool noter) {
  if (noter) journaliser('B', 0, 1);
  ecrireLed(0, 0, 0);
  Serial.println("Batterie vide : veille profonde");
  Serial.flush();
  esp_sleep_enable_timer_wakeup(VEILLE_VIDE_US);
  esp_deep_sleep_start();
}

// ---------- Programme ----------

void setup() {
  // nouvelle version installée sans fil : on la confirme, sinon le chargeur reviendrait à l'ancienne
  esp_ota_mark_app_valid_cancel_rollback();
  setCpuFrequencyMhz(80);
  Serial.begin(115200);

  initLed();
  ecrireLed(0, 0, 0);

  // batterie d'abord : si elle est vide, on se rendort tout de suite (pas de boucle de redémarrages)
  charger();
  analogSetPinAttenuation(PIN_BAT, ADC_11db);
  mesurerBatterie();
  bool reveilVeille = esp_reset_reason() == ESP_RST_DEEPSLEEP;
  if (batMv > BAT_PRESENTE_MV && batMv < (reveilVeille ? BAT_REPRISE_MV : BAT_COUPURE_MV))
    dormirBatterieVide(!reveilVeille);              // une seule ligne au journal, pas à chaque contrôle

  delay(500);
  Serial.println("Réveil enfants v18");

  appliquerFuseau();
  bool entretien = (rtcMagie == RTC_MAGIE_ENTRETIEN);
  if (rtcMagie == RTC_MAGIE || entretien) {     // redémarrage logiciel : on reprend l'heure d'avant
    struct timeval tv = {(time_t)rtcHeure + 1, 0};
    settimeofday(&tv, nullptr);
    Serial.println("Heure reprise après redémarrage");
  }
  rtcMagie = 0;

  journaliser('R', entretien ? 100 : (uint8_t)esp_reset_reason(), 1);   // chaque démarrage, avec sa cause
  prochainJournal = millis() + JOURNAL_MS;

  BLEDevice::init(nomReveil);
  String a = BLEDevice::getAddress().toString().c_str();
  a.toUpperCase();
  copier(adresse, sizeof(adresse), a.substring(a.length() >= 8 ? a.length() - 8 : 0));
  BLEDevice::setMTU(185);
  serveur = BLEDevice::createServer();
  serveur->setCallbacks(new ServeurCallbacks());
  BLEService* service = serveur->createService(SERVICE_UUID);
  carac = service->createCharacteristic(
      CHAR_UUID, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE);
  carac->setCallbacks(new CaracCallbacks());
  carac->setValue(statut().c_str());
  BLECharacteristic* maj = service->createCharacteristic(
      OTA_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  maj->setCallbacks(new MajCallbacks());
  BLECharacteristic* jrn = service->createCharacteristic(JOURNAL_UUID, BLECharacteristic::PROPERTY_READ);
  jrn->setCallbacks(new JournalCallbacks());
  service->start();

  BLEAdvertising* pub = BLEDevice::getAdvertising();
  pub->addServiceUUID(SERVICE_UUID);
  pub->setScanResponse(true);
  pub->setMinInterval(1600);  // une annonce toutes les 1 à 1,25 s (unités de 0,625 ms) : moins de courant
  pub->setMaxInterval(2000);
  BLEDevice::startAdvertising();
  Serial.println("Bluetooth actif");
  initEnergie();
}

// Redémarrage d'entretien : une fois par jour vers 14 h, seulement si rien n'est en cours
// (LED éteinte, pas de sieste ni d'aperçu, pas de téléphone, pas de mise à jour), et après 12 h de marche
// au moins (donc une seule fois par jour). L'heure est gardée.
unsigned long prochainEntretien = 0;
void verifierEntretien() {
  if (millis() < prochainEntretien) return;
  prochainEntretien = millis() + 60000;
  if (millis() < 12UL * 3600UL * 1000UL || !heureConnue() || connecte || majEtat == 1 || siesteFin || apercu >= 0) return;
  if (etatCourant() != ETEINT || actuel[0] + actuel[1] + actuel[2] > 0.001f) return;
  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);
  if (tm.tm_hour != 14) return;
  Serial.println("Redémarrage d'entretien");
  redemarrerEnGardantLHeure(true);
}

void loop() {
  if (redemarrage && millis() > redemarrage) redemarrerEnGardantLHeure(false);
  verifierEntretien();
  if (millis() > prochainJournal) {
    journaliser('Q', (uint8_t)min(255, (int)changementsUsb), connexionsHeure);
    changementsUsb = 0;
    connexionsHeure = 0;
    prochainJournal = millis() + JOURNAL_MS;
  }
  if (millis() > prochaineMesure) {
    mesurerBatterie();
    prochaineMesure = millis() + 10000;
    if (batMv > BAT_PRESENTE_MV && batMv < BAT_COUPURE_MV && majEtat != 1) dormirBatterieVide(true);
  }
  float c[3];
  Etat e = etatCourant();
  cible(e, c);
  bool eclair = (e == INCONNU) || (e == VERT && batBasse);
  float k = eclair ? 1.0f : 0.03f;  // fondu doux (sauf clignotements)
  for (int i = 0; i < 3; i++) actuel[i] += (c[i] - actuel[i]) * k;
  ecrireLed(actuel[0], actuel[1], actuel[2]);
  surveillerUsb();
  gererBluetooth();
  // la boucle ne tourne vite que pendant un fondu ou un clignotement ; sinon une fois par demi-seconde
  bool change = eclair || e == MAJ || redemarrage;
  for (int i = 0; i < 3; i++) if (fabsf(c[i] - actuel[i]) > 0.002f) change = true;
  if (!change) for (int i = 0; i < 3; i++) actuel[i] = c[i];
  delay(change ? 20 : 500);
}
