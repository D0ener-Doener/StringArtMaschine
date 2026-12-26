#pragma once

const char SEITE[] PROGMEM = R"html(<!DOCTYPE html>
<html lang="de"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>String-Art-Maschine</title>
<style>
body{font:16px/1.5 system-ui,sans-serif;max-width:32rem;margin:auto;padding:1rem;background:#faf7f2;color:#2b2622}
h1{font-size:1.4rem}h2{font-size:1rem;margin:1.5rem 0 .5rem}
select{font:inherit;padding:.6rem;width:100%}
input[type=number]{font:inherit;padding:.6rem;width:6rem}
button{font:inherit;padding:.6rem .9rem;margin:.15rem 0;border:1px solid #b9ab98;border-radius:.4rem;background:#fff;color:inherit}
#stopp{background:#b3261e;color:#fff;border-color:#b3261e;width:100%;font-weight:600}
progress{width:100%}#sprache{float:right}
</style>
<button id="sprache">English</button>
<h1>String-Art-Maschine</h1>
<p id="text" role="status">Verbinde …</p>
<progress id="balken" max="1" value="0" aria-label="Fortschritt"></progress>
<button id="stopp" data-b="stopp">Sofort anhalten</button>
<p>„Sofort anhalten“ geht nur, solange WLAN da ist. Sonst die Steckdosenleiste ausschalten.</p>
<h2>Weitermachen nach einem Abbruch</h2>
<p>Nach Stromausfall, Stopp oder Fadenriss: zuerst den Faden an der Nadel abschneiden. Steht die Nadel innen, den Teller von Hand drehen, bis sie vor einer Lücke steht. Dann den Knopf drücken, den Nullpunkt neu speichern und den Knopf noch einmal drücken. Die Maschine fährt zum letzten umwickelten Nagel. Dort den Faden festknoten und „Start / Weiter“ drücken.</p>
<p>Ist der Faden gerissen, vorher die letzte Linie eintragen, die noch fest hängt. Der Nagel dazu steht dann oben:</p>
<input id="linie" type="number" min="0" inputmode="numeric" aria-label="Linie"> <button id="setze">Linie übernehmen</button>
<button data-b="vorbereiten">Weitermachen vorbereiten</button>
<h2>Bildgröße</h2>
<select id="groesse" aria-label="Bildgröße">
<option value="0">50 cm, 256 Nägel, Turm ganz vorn</option>
<option value="1">40 cm, 200 Nägel, zweites Lochpaar</option>
<option value="2">32 cm, 160 Nägel, drittes Lochpaar</option>
<option value="3">25,6 cm, 128 Nägel, Turm ganz hinten</option>
</select>
<h2>1. Nagelfolge laden</h2>
<input type="file" id="datei" accept=".txt" aria-label="Nagelfolge">
<p>Dateien vom eigenen Generator oder die TXT von stringar.com. Dort vorher die Nagelzahl dieser Bildgröße einstellen.</p>
<h2>2. Einrichten</h2>
<button data-b="einrichten">Einrichten starten</button>
<p>Der Hebel stellt sich senkrecht, der Motor hält den Teller. Nach jedem Einschalten den Nullpunkt neu setzen: Teller drehen, bis die Nadel genau vor der Lücke zwischen Nagel <span id="letzter">255</span> und Nagel 0 steht, und speichern.</p>
<button data-b="drehen" data-n="-10">−10 Nägel</button>
<button data-b="drehen" data-n="-1">−1</button>
<button data-b="drehen" data-w="-8">−fein</button>
<button data-b="drehen" data-w="8">+fein</button>
<button data-b="drehen" data-n="1">+1</button>
<button data-b="drehen" data-n="10">+10 Nägel</button><br>
<button data-b="null">Als Nullpunkt speichern</button>
<p>Jede neue Platte einmal ausmessen. Die Maschine fährt 8 Lücken an, du stellst die Nadel jeweils mittig:</p>
<button data-b="messen">Ausmessen starten</button>
<button data-b="messwert">Messwert speichern</button>
<h2>3. Wickeln</h2>
<button data-b="startnagel">Zum Startnagel</button>
<button data-b="start">Start / Weiter</button>
<button data-b="pause">Pause</button>
<p><label><input type="checkbox" id="kontrolle"> Kontrollpause: alle 200 Linien anhalten</label></p>
<p>Einen gerissenen Faden bemerkt die Maschine nicht. Bleib in der Nähe und schau ab und zu hin.</p>
<h2>Platte wechseln</h2>
<p>Einmal drücken, Turm abnehmen, Platte tauschen, Turm wieder festschrauben, noch einmal drücken:</p>
<button data-b="wechsel">Platte wechseln</button>
<h2>Nadel einstellen</h2>
<p>Nur bei ruhender Maschine. Außen muss der Hebel genau senkrecht stehen:</p>
<button data-b="senkrecht" data-w="-1">−1°</button>
<button data-b="senkrecht" data-w="1">+1°</button> <span id="senkrecht"></span>
<p>Schwenkweite nach innen. Mehr Grad heißt weiter innen und höher:</p>
<button data-b="innen" data-w="-1">−1°</button>
<button data-b="innen" data-w="1">+1°</button> <span id="innen"></span>
<p>Zum Prüfen muss die Nadel mitten vor einer Lücke stehen:</p>
<button data-b="probe">Nadel nach innen / außen</button>
<h2>Richtungen, nur beim ersten Einrichten</h2>
<p>Bei „+10 Nägel“ muss sich der Teller von oben gesehen im Uhrzeigersinn drehen. Sonst wird das Bild gespiegelt:</p>
<button data-b="tellerrichtung">Teller andersherum</button>
<p>Die Nadel muss nach innen zur Bildmitte schwenken, nicht zu dir:</p>
<button data-b="hebelrichtung">Hebel andersherum</button>
<p>Öffnet sich stringart.local einmal nicht, nimm diese Adresse: <span id="ip"></span></p>
<script>
const $=i=>document.getElementById(i);let hinweis="",schritte=160;
// Übersetzung: deutscher Text -> Englisch. Die Meldungen der Firmware stehen mit drin,
// neue Texte also hier ergänzen. Fehlt einer, erscheint er auf Deutsch.
const EN={
"String-Art-Maschine":"String Art Machine",
"Sofort anhalten":"Stop now",
"„Sofort anhalten“ geht nur, solange WLAN da ist. Sonst die Steckdosenleiste ausschalten.":"“Stop now” only works while Wi-Fi is connected. Otherwise switch off the power strip.",
"Weitermachen nach einem Abbruch":"Resume after an interruption",
"Nach Stromausfall, Stopp oder Fadenriss: zuerst den Faden an der Nadel abschneiden. Steht die Nadel innen, den Teller von Hand drehen, bis sie vor einer Lücke steht. Dann den Knopf drücken, den Nullpunkt neu speichern und den Knopf noch einmal drücken. Die Maschine fährt zum letzten umwickelten Nagel. Dort den Faden festknoten und „Start / Weiter“ drücken.":"After a power failure, a stop or a broken thread: first cut the thread at the needle. If the needle is on the inside, turn the turntable by hand until it stands in front of a gap. Then press the button, save the zero point again and press the button once more. The machine moves to the last wound nail. Knot the thread there and press “Start / Resume”.",
"Ist der Faden gerissen, vorher die letzte Linie eintragen, die noch fest hängt. Der Nagel dazu steht dann oben:":"If the thread broke, first enter the last line that is still tight. Its nail is then shown at the top:",
"Linie übernehmen":"Use this line",
"Linie":"Line",
"Weitermachen vorbereiten":"Prepare to resume",
"Bildgröße":"Picture size",
"50 cm, 256 Nägel, Turm ganz vorn":"50 cm, 256 nails, tower at the very front",
"40 cm, 200 Nägel, zweites Lochpaar":"40 cm, 200 nails, second pair of holes",
"32 cm, 160 Nägel, drittes Lochpaar":"32 cm, 160 nails, third pair of holes",
"25,6 cm, 128 Nägel, Turm ganz hinten":"25.6 cm, 128 nails, tower at the very back",
"1. Nagelfolge laden":"1. Load a nail sequence",
"Nagelfolge":"Nail sequence",
"Dateien vom eigenen Generator oder die TXT von stringar.com. Dort vorher die Nagelzahl dieser Bildgröße einstellen.":"Files from the included generator or the TXT from stringar.com. Set the number of nails for this picture size there first.",
"2. Einrichten":"2. Set up",
"Einrichten starten":"Start setup",
"Der Hebel stellt sich senkrecht, der Motor hält den Teller. Nach jedem Einschalten den Nullpunkt neu setzen: Teller drehen, bis die Nadel genau vor der Lücke zwischen Nagel":"The lever moves to vertical and the motor holds the turntable. Set the zero point again every time you switch on: turn the turntable until the needle is exactly in front of the gap between nail",
"und Nagel 0 steht, und speichern.":"and nail 0, then save.",
"−10 Nägel":"−10 nails",
"+10 Nägel":"+10 nails",
"−fein":"−fine",
"+fein":"+fine",
"Als Nullpunkt speichern":"Save as zero point",
"Jede neue Platte einmal ausmessen. Die Maschine fährt 8 Lücken an, du stellst die Nadel jeweils mittig:":"Measure every new board once. The machine moves to 8 gaps and you centre the needle in each one:",
"Ausmessen starten":"Start measuring",
"Messwert speichern":"Save reading",
"3. Wickeln":"3. Wind",
"Zum Startnagel":"Go to start nail",
"Start / Weiter":"Start / Resume",
"Kontrollpause: alle 200 Linien anhalten":"Check pause: stop every 200 lines",
"Einen gerissenen Faden bemerkt die Maschine nicht. Bleib in der Nähe und schau ab und zu hin.":"The machine does not notice a broken thread. Stay nearby and check on it from time to time.",
"Platte wechseln":"Change board",
"Einmal drücken, Turm abnehmen, Platte tauschen, Turm wieder festschrauben, noch einmal drücken:":"Press once, take off the tower, swap the board, screw the tower back on, press again:",
"Nadel einstellen":"Adjust the needle",
"Nur bei ruhender Maschine. Außen muss der Hebel genau senkrecht stehen:":"Only while the machine is at rest. On the outside the lever must be exactly vertical:",
"Schwenkweite nach innen. Mehr Grad heißt weiter innen und höher:":"Swing angle to the inside. More degrees means further in and higher:",
"Zum Prüfen muss die Nadel mitten vor einer Lücke stehen:":"To check, the needle must be centred in front of a gap:",
"Nadel nach innen / außen":"Swing needle in / out",
"Richtungen, nur beim ersten Einrichten":"Directions, only for the first setup",
"Bei „+10 Nägel“ muss sich der Teller von oben gesehen im Uhrzeigersinn drehen. Sonst wird das Bild gespiegelt:":"With “+10 nails” the turntable must turn clockwise when seen from above. Otherwise the picture is mirrored:",
"Teller andersherum":"Reverse turntable",
"Die Nadel muss nach innen zur Bildmitte schwenken, nicht zu dir:":"The needle must swing in towards the centre of the picture, not towards you:",
"Hebel andersherum":"Reverse lever",
"Öffnet sich stringart.local einmal nicht, nimm diese Adresse:":"If stringart.local does not open, use this address:",
"Verbinde …":"Connecting …",
"Fortschritt":"Progress",
"Keine Verbindung zur Maschine.":"No connection to the machine.",
"Steht die Nadel genau vor einer Lücke? Wenn nicht: abbrechen und den Teller von Hand drehen. Finger weg von Nadel und Zahnrädern.":"Is the needle exactly in front of a gap? If not, cancel and turn the turntable by hand. Keep your fingers away from the needle and the gears.",
"Drehrichtung des Tellers wirklich tauschen? Nullpunkt und Messwerte aller Größen werden gelöscht.":"Really reverse the turntable? The zero point and the readings of all sizes will be deleted.",
"Schwenkrichtung der Nadel wirklich tauschen?":"Really reverse the swing direction of the needle?",
"Steht der Turm im passenden Lochpaar und liegt die passende Platte auf?":"Is the tower in the matching pair of holes and the matching board in place?",
"Bereit. Bitte „Einrichten starten“ drücken.":"Ready. Please press “Start setup”.",
"Die Nadel steht außen. Teller mit den Tasten drehen, bis die Nadel vor der Lücke zwischen dem letzten Nagel und Nagel 0 steht. Dann als Nullpunkt speichern.":"The needle is on the outside. Turn the turntable with the buttons until the needle is in front of the gap between the last nail and nail 0. Then save it as the zero point.",
"Der Teller lässt sich nur drehen, wenn die Nadel außen steht.":"The turntable can only be turned while the needle is on the outside.",
"Zu weit: Messpunkt liegt höchstens eine halbe Lücke daneben. Nullpunkt prüfen.":"Too far: a measuring point is off by half a gap at most. Check the zero point.",
"Nadel auf Lückenmitte stellen, dann Messwert speichern.":"Centre the needle in the gap, then save the reading.",
"Nullpunkt einstellen und speichern.":"Set the zero point and save it.",
"Bitte zuerst „Einrichten starten“ drücken.":"Please press “Start setup” first.",
"Nullpunkt gespeichert. Jetzt noch einmal „Weitermachen vorbereiten“ drücken.":"Zero point saved. Now press “Prepare to resume” again.",
"Nullpunkt gespeichert. Neue Platte: jetzt ausmessen. Sonst: Zum Startnagel.":"Zero point saved. New board: measure it now. Otherwise: go to the start nail.",
"Die Nadel steht wieder außen.":"The needle is back on the outside.",
"Das geht nur, wenn die Nadel außen steht.":"This only works while the needle is on the outside.",
"Die Nadel steht innen. Höhe über dem Holz prüfen, dann denselben Knopf noch einmal drücken.":"The needle is on the inside. Check its height above the wood, then press the same button again.",
"Gespeichert. Der Hebel soll jetzt genau senkrecht stehen.":"Saved. The lever should now be exactly vertical.",
"Das geht nur, wenn die Maschine nicht wickelt.":"This only works while the machine is not winding.",
"Gespeichert. Mehr Grad heißt: weiter innen und höher über den Fäden.":"Saved. More degrees means further in and higher above the threads.",
"Die Nadel zuerst mit „Nadel nach innen / außen“ zurückschwenken.":"First swing the needle back with “Swing needle in / out”.",
"Gespeichert. Der Hebel schwenkt jetzt andersherum. Mit „Nadel nach innen / außen“ prüfen.":"Saved. The lever now swings the other way. Check it with “Swing needle in / out”.",
"Nicht mitten in einem Bild: Der Rest würde gespiegelt.":"Not in the middle of a picture: the rest would be mirrored.",
"Gespeichert. Der Teller dreht jetzt andersherum. Nullpunkt neu setzen und die Platte ausmessen.":"Saved. The turntable now turns the other way. Set the zero point again and measure the board.",
"Bitte zuerst den Nullpunkt speichern.":"Please save the zero point first.",
"Ausmessen geht nur, wenn die Nadel außen steht.":"Measuring only works while the needle is on the outside.",
"Bitte zuerst das Ausmessen starten.":"Please start measuring first.",
"Platte ausgemessen. Weiter mit: Zum Startnagel.":"Board measured. Next: go to the start nail.",
"Bitte zuerst eine Nagelfolge laden.":"Please load a nail sequence first.",
"Die Nadel steht innen. Mit Start geht es weiter.":"The needle is on the inside. Press Start to go on.",
"Diese Folge ist fertig. Zum Wiederholen neu laden.":"This sequence is finished. Load it again to repeat it.",
"Faden am Nagel direkt rechts neben der Nadel festknoten (von vorn gesehen), das alte Fadenende gleich mit. Dann Start / Weiter.":"Knot the thread to the nail directly right of the needle (seen from the front), together with the old thread end. Then press Start / Resume.",
"Faden am Nagel direkt rechts neben der Nadel festknoten (von vorn gesehen), dann Start.":"Knot the thread to the nail directly right of the needle (seen from the front), then press Start.",
"Die Nadel zuerst wieder nach außen schwenken.":"First swing the needle back to the outside.",
"Bitte zuerst zum Startnagel fahren und den Faden festknoten.":"Please go to the start nail and knot the thread first.",
"Wickelt.":"Winding.",
"Pause. Position bleibt erhalten.":"Paused. The position is kept.",
"Kontrollpause. Ist der Faden noch heil und straff? Dann Start / Weiter.":"Check pause. Is the thread still intact and tight? Then press Start / Resume.",
"Fertig! Faden festknoten und abschneiden.":"Done! Knot the thread and cut it.",
"Diese Linie gibt es in der Folge nicht.":"This line does not exist in the sequence.",
"Bitte zuerst „Sofort anhalten“ drücken und den Faden an der Nadel abschneiden.":"Please press “Stop now” first and cut the thread at the needle.",
"Linie gespeichert. Jetzt „Weitermachen vorbereiten“ drücken.":"Line saved. Now press “Prepare to resume”.",
"Turm abnehmen und Platte wechseln, ohne den Teller zu drehen. Turm wieder festschrauben, dann denselben Knopf noch einmal drücken.":"Take off the tower and change the board without turning the turntable. Screw the tower back on, then press the same button again.",
"Neue Platte: jetzt das Ausmessen starten.":"New board: start measuring now.",
"Jetzt den Nullpunkt einstellen.":"Now set the zero point.",
"Zuerst den Turm wieder festschrauben und noch einmal „Platte wechseln“ drücken.":"First screw the tower back on and press “Change board” again.",
"Angehalten. Faden an der Nadel abschneiden. Teller von Hand drehen, bis die Nadel vor einer Lücke steht. Dann „Weitermachen vorbereiten“ drücken.":"Stopped. Cut the thread at the needle. Turn the turntable by hand until the needle is in front of a gap. Then press “Prepare to resume”.",
"Angehalten. Teller von Hand drehen, bis die Nadel vor einer Lücke steht. Dann „Einrichten starten“ drücken.":"Stopped. Turn the turntable by hand until the needle is in front of a gap. Then press “Start setup”.",
"Bitte die Seite über http://stringart.local öffnen.":"Please open the page at http://stringart.local.",
"Die Maschine arbeitet gerade.":"The machine is busy.",
"Diese Nagelfolge ist für eine andere Nagelzahl. Bildgröße oben umstellen oder die Folge mit der passenden Nagelzahl neu berechnen.":"This nail sequence is for a different number of nails. Change the picture size above or calculate the sequence again with the right number.",
"Diese Datei ist keine gültige Nagelfolge.":"This file is not a valid nail sequence.",
"Speichern fehlgeschlagen.":"Saving failed.",
"Angefangenes Bild gefunden. Faden an der Nadel abschneiden. Teller von Hand drehen, bis die Nadel vor einer Lücke steht. Dann „Weitermachen vorbereiten“ drücken.":"Unfinished picture found. Cut the thread at the needle. Turn the turntable by hand until the needle is in front of a gap. Then press “Prepare to resume”.",
"Diese Größe gibt es nicht.":"This size does not exist.",
"Unbekannter Befehl.":"Unknown command."};
const MUSTER=[
  [/^Messpunkt (\d) von 8: Nadel mit den Fein-Tasten auf Lückenmitte stellen, dann speichern\.$/,"Measuring point $1 of 8: centre the needle in the gap with the fine buttons, then save."],
  [/Datei von stringar\.com erkannt und umgerechnet\. ?/,"File from stringar.com detected and converted. "],
  [/Achtung: An Nagel (\d+) kommen (\d+) Fäden an, geprüft ist nur bis (\d+)\. Die Nadel kann hängen bleiben\. Besser weniger Linien wählen\./,"Warning: nail $1 gets $2 threads, only up to $3 has been checked. The needle may get caught. Better choose fewer lines."]];
let en=false;
try{en=(localStorage.getItem("sprache")||(navigator.language||"").slice(0,2))!=="de"}catch{}
const T=s=>!en?s:EN[s]||MUSTER.reduce((a,[m,e])=>a.replace(m,e),s);
const feste=[];
for(const w=document.createTreeWalker(document.body,NodeFilter.SHOW_TEXT);w.nextNode();){const s=w.currentNode.data.trim();
  if(EN[s])feste.push([w.currentNode,w.currentNode.data.split(s),s])}
const namen=[...document.querySelectorAll("[aria-label]")].map(e=>[e,e.getAttribute("aria-label")]);
function sprache(){
  document.documentElement.lang=en?"en":"de";document.title=T("String-Art-Maschine");
  feste.forEach(([k,[a,b],s])=>k.data=a+T(s)+b);namen.forEach(([e,s])=>e.setAttribute("aria-label",T(s)));
  $("sprache").textContent=en?"Deutsch":"English";$("sprache").lang=en?"de":"en";
}
$("sprache").onclick=()=>{en=!en;try{localStorage.setItem("sprache",en?"en":"de")}catch{}sprache();zeige()};
const vor="Steht die Nadel genau vor einer Lücke? Wenn nicht: abbrechen und den Teller von Hand drehen. Finger weg von Nadel und Zahnrädern.";
const FRAGEN={einrichten:vor,vorbereiten:vor,probe:vor,
  tellerrichtung:"Drehrichtung des Tellers wirklich tauschen? Nullpunkt und Messwerte aller Größen werden gelöscht.",
  hebelrichtung:"Schwenkrichtung der Nadel wirklich tauschen?"};
async function sende(url,opt){
  try{const r=await fetch(url,opt);const t=await r.text();hinweis=t==="ok"?"":t}
  catch{hinweis="Keine Verbindung zur Maschine."}
  zeige();
}
document.querySelectorAll("[data-b]").forEach(k=>k.onclick=()=>
  (!FRAGEN[k.dataset.b]||confirm(T(FRAGEN[k.dataset.b])))&&sende("/befehl?name="+k.dataset.b+"&wert="+(k.dataset.n?k.dataset.n*schritte:k.dataset.w||0),{method:"POST"}));
$("setze").onclick=()=>{if($("linie").value!=="")sende("/befehl?name=linie&wert="+Number($("linie").value),{method:"POST"})};
$("kontrolle").onchange=e=>{const an=e.target.checked?1:0;e.target.blur();sende("/befehl?name=kontrolle&wert="+an,{method:"POST"})};
function dauer(s){const m=Math.max(1,Math.round(s/60));return m<60?m+" min":Math.floor(m/60)+" h "+m%60+" min"}
$("datei").onchange=async e=>{const f=e.target.files[0];
  if(f)await sende("/folge",{method:"POST",headers:{"Content-Type":"text/plain"},body:await f.text()});
  e.target.value=""};
$("groesse").onchange=e=>{e.target.blur();
  if(confirm(T("Steht der Turm im passenden Lochpaar und liegt die passende Platte auf?")))sende("/groesse?wert="+e.target.value,{method:"POST"});
  else zeige()};
async function zeige(){
  try{const s=await(await fetch("/status")).json();
    $("text").textContent=(hinweis?T(hinweis)+" ":"")+T(s.text)+
      (s.gesamt?(en?` Line ${s.linie} of ${s.gesamt}, thread at nail ${s.nagel}.`:` Linie ${s.linie} von ${s.gesamt}, Faden an Nagel ${s.nagel}.`)+
        (s.rest?(en?` About ${dauer(s.rest)} left.`:` Noch etwa ${dauer(s.rest)}.`):""):"");
    $("kontrolle").checked=!!s.kontrolle;$("ip").textContent="http://"+s.ip;
    schritte=s.schritte;$("letzter").textContent=s.naegel-1;
    if(document.activeElement!==$("groesse"))$("groesse").value=s.groesse;
    $("senkrecht").textContent=`Servo ${s.senkrecht}°`;$("innen").textContent=`${s.innen}°`;
    $("balken").value=s.gesamt?s.linie/s.gesamt:0;
  }catch{$("text").textContent=T("Keine Verbindung zur Maschine.")}
}
sprache();setInterval(zeige,1500);zeige();
</script></html>)html";
