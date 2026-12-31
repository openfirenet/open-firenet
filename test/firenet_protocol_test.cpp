// Parité g++ du cœur protocole Open Firenet.
// Compile : g++ -std=c++17 firenet_protocol_test.cpp -o /tmp/ft && /tmp/ft
#include "firenet_protocol.h"
#include <cassert>
#include <iostream>
using namespace firenet;
static int ok=0, ko=0;
#define CHECK(sec,name,cond) do{ if(cond) ok++; else {ko++; \
  std::cout<<"ECHEC ["<<sec<<"] "<<name<<"\n";} }while(0)

int main(){
  // §4.1 filtre
  for(uint8_t b : {0x16,0x00,0x01,0x7F,0x80,0xFF}) CHECK("4.1","rejet",!byteAccepted(b));
  for(uint8_t b : {0x02,0x03,0x06,0x09,0x0A,0x0D,0x15,0x20,0x33,0x7E}) CHECK("4.1","accept",byteAccepted(b));

  // Both sensor tables must fit the short USB writes without splitting a field.
  for (int generation : {1, 2}) {
    std::string frame = "GET_SENSORS=0; ";
    int count = generation == 2 ? 87 : 88;
    for (int i = 0; i < count; ++i) frame += sensName(i, generation) + "=0; ";
    auto data = reinterpret_cast<const uint8_t*>(frame.data());
    CHECK("USB", "first write ends before flame", frame.substr(0, usbChunkSize(data, frame.size(), 0)) ==
          "GET_SENSORS=0; roomTemp=0; ");
    std::string sent;
    while (sent.size() < frame.size()) {
      size_t n = usbChunkSize(data, frame.size(), sent.size());
      if (n < 2 || n > 32 || n > frame.size() - sent.size()) break;
      sent.append(frame, sent.size(), n);
      if (sent.compare(sent.size() - 2, 2, "; ") != 0) break;
    }
    CHECK("USB", "every registration field sent intact", sent == frame);
  }
  const std::string control = "GET_CONTROLS=1; revision=0; onOff=1; ";
  CHECK("USB", "other frames keep their chunk size",
        usbChunkSize(reinterpret_cast<const uint8_t*>(control.data()), control.size(), 0) == 32);

  // §5.3 codec hexa
  CHECK("5.3","maj", hexEncode(std::string(1,(char)0xAB))=="AB");
  CHECK("5.3","aller-retour", hexDecode(hexEncode("MonSSID"))=="MonSSID");
  CHECK("5.3","minuscules", hexDecode("6d6f6e")=="mon");
  CHECK("5.3","borne 31 octets", hexDecode(std::string(80,'4')).size()==31);
  CHECK("5.3","hex reconnu", isHexText("4D6F6e") && !isHexText("iot") && !isHexText("4D6") && !isHexText(""));
  CHECK("5.3","un nom en clair n'est pas decode", hexDecodeIfHex("iot")=="iot" && hexDecodeIfHex("Livebox-1234")=="Livebox-1234");
  CHECK("5.3","un nom en hexa est decode", hexDecodeIfHex("4D6F6E53534944")=="MonSSID");
  CHECK("5.3","MonSSID connu", hexEncode("MonSSID")=="4D6F6E53534944");

  // §7.2 tokeniseur : jetons vides conservés
  auto v = parseStatusFrame("X=0;\na\n\nb\n");
  CHECK("7.2","3 jetons dont un vide", v.size()==3 && v[0]=="a" && v[1]=="" && v[2]=="b");

  // complete 19-field status frame (V1)
  std::string f = "GET_CDCDEVICE_STATUS=0;\n2\n1\n0\n0\n1\n0\n0\n101\n112\n360\n0\n-52\n"
                  "17800020\nfHTeLam2\n0\nMonSSID\nMonMotDePasse\n192.168.1.42\n"
                  "AA:BB:CC:DD:EE:FF\n";
  auto w = parseStatusFrame(f);
  CHECK("7.2","19 fields", w.size()==19);
  CHECK("7.2","plain text ssid", w.size()>15 && w[15]=="MonSSID");

  // trame avec champs chaîne vides (id/token/ip/mac vides)
  std::string e = "POST_CDCDEVICE_STATUS=0;\n0\n1\n0\n0\n0\n0\n0\n101\n112\n360\n0\n0\n\n\n0\nAB\nCD\n\n\n";
  auto x = parseStatusFrame(e);
  CHECK("7.2","champs vides -> pas de décalage", x.size()>=17 && x[12]=="" && x[13]=="" && x[15]=="AB");

  // §12 constantes de version
  CHECK("12","DT=1", DT==1);
  CHECK("5","19 champs déclarés", NUM_FIELDS==19);
  CHECK("13","room target ×10", CTRL_ROOM_TARGET_SCALE==10);

  // libellés positionnels (§13/§14)
  CHECK("13","ctrl 1 = onOff", ctrlName(1)=="onOff");
  CHECK("13","ctrl 3 = targetStage", ctrlName(3)=="targetStage");
  CHECK("13","ctrl 23 = convectionFan1Active", ctrlName(23)=="convectionFan1Active");
  CHECK("13","ctrl 24 = convectionFan1Level", ctrlName(24)=="convectionFan1Level");
  CHECK("13","ctrl 25 = convectionFan1Area", ctrlName(25)=="convectionFan1Area");
  CHECK("13","ctrl 26 = convectionFan2Active", ctrlName(26)=="convectionFan2Active");
  CHECK("13","ctrl 27 = convectionFan2Level", ctrlName(27)=="convectionFan2Level");
  CHECK("13","ctrl 28 = convectionFan2Area", ctrlName(28)=="convectionFan2Area");
  CHECK("14","sens 0 = roomTemp", sensName(0)=="roomTemp");
  // official record order (Rika cloud field order): 5 statusWarning, 13 outputAirFlaps, 14 its target position
  CHECK("14","sens 5 = statusWarning, 13/14 = airFlaps/airFlapsTarget",
        sensName(5)=="statusWarning" && sensName(13)=="airFlaps" && sensName(14)=="airFlapsTarget");
  CHECK("14","V1 position 12 = airFlaps (DOMO 13), 87 records named", sensName(12,2)=="airFlaps" && sensName(87)=="debug4");
  CHECK("14","sens 31 = mainState", sensName(31)=="mainState");
  CHECK("14","sens 33 = rssi", sensName(33)=="rssi");
  CHECK("13","control non identifié -> cNN", ctrlName(38)=="c38");
  CHECK("13","control 6 = ecoMode, 33..37 = debug0..debug4 (official names)", ctrlName(6)=="ecoMode" && ctrlName(33)=="debug0" && ctrlName(37)=="debug4");
  CHECK("13","V1 record 4 = roomTarget, 5 = ecoMode (no bakeTarget on the 2.27)", ctrlName(4,2)=="roomTarget" && ctrlName(5,2)=="ecoMode");
  CHECK("13","V1 records 6 / 19 = heatTimeMon1 / heatTimeSun2", ctrlName(6,2)=="heatTimeMon1" && ctrlName(19,2)=="heatTimeSun2");
  CHECK("13","V1 record 20 / 21 = heatingTimesActive / setBackTemp", ctrlName(20,2)=="heatingTimesActive" && ctrlName(21,2)=="setBackTemp");
  CHECK("13","V1 records 29 / 30 / 31 = frostProtectionTemp / roomTempOffset / roomSensorPower",
        ctrlName(29,2)=="frostProtectionTemp" && ctrlName(30,2)=="roomTempOffset" && ctrlName(31,2)=="roomSensorPower");
  CHECK("13","V1 record 36 = DOMO 37 = debug4", ctrlName(36,2)=="debug4");
  CHECK("13","ctrlIndexByName label / cNN / unknown", ctrlIndexByName("onOff")==1 && ctrlIndexByName("c40")==40 && ctrlIndexByName("ecoMode")==6 && ctrlIndexByName("foo")==-1 && ctrlIndexByName("")==-1);

  // §5.4 log password redaction
  std::string sanF = sanitizeForLog(f);
  CHECK("5.4","wpa2 redacted", sanF.find("MonMotDePasse") == std::string::npos && sanF.find("********") != std::string::npos);
  auto sanFields = parseStatusFrame(sanF);
  CHECK("5.4","all other fields intact", sanFields.size()==19 && sanFields[16]=="********" && sanFields[15]=="MonSSID" && sanFields[0]=="2" && sanFields[7]=="101");
  std::string noStatus = "POST_CONTROLS=1; onOff=1; roomTarget=200; MonMotDePasse=0; ";
  CHECK("5.4","non-status frame untouched", sanitizeForLog(noStatus) == noStatus);
  std::string emptyPass = "GET_CDCDEVICE_STATUS=0;\n2\n1\n0\n0\n1\n0\n0\n101\n112\n360\n0\n-52\n17800020\nfHTeLam2\n0\nMonSSID\n\n192.168.1.42\nAA:BB:CC:DD:EE:FF\n";
  CHECK("5.4","empty password stays empty", sanitizeForLog(emptyPass) == emptyPass);
  CHECK("5.4","SETWEBPASS hidden", sanitizeForLog("\nSETWEBPASS:Fen\xC3\xAAtre-42\n") == "\nSETWEBPASS:********\n");
  CHECK("5.4","SETOTAPASS hidden", sanitizeForLog("SETOTAPASS:secret\r\nGETINFO\n") == "SETOTAPASS:********\r\nGETINFO\n");
  CHECK("5.4","SETWIFI network and password hidden", sanitizeForLog("SETWIFI:MonSSID:MonMotDePasse") == "SETWIFI:********");
  CHECK("5.4","removal (empty) left as is", sanitizeForLog("SETWEBPASS:\n") == "SETWEBPASS:\n");
  CHECK("5.4","two commands in one frame", sanitizeForLog("SETOTAPASS:a\nSETWEBPASS:b\n") == "SETOTAPASS:********\nSETWEBPASS:********\n");

  std::cout << ok << " checks passed, " << ko << " failures\n";
  return ko?1:0;
}
