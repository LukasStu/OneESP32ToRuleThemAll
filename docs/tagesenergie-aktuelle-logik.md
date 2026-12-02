# Berechnung der Tagesenergie

Das Template [wp_daily_energy_combined.yaml](../yaml/wp_daily_energy_combined.yaml)
wertet je Zähler zwei CAN-Properties aus: `TAG_KWH` und `TAG_WH`. Bei der
WPL 13 ACS Classic betrifft das Strom und Wärmeertrag, jeweils für Heizung
und Warmwasser.

Für die WPL 13 ACS Classic bleiben die bisherigen Zähler mit Abfrage beim
Manager `0x480` im Fünf-Minuten-Takt erhalten. Vier zusätzliche Sensoren mit
Suffix `_FAST` fragen dieselben Properties minütlich bei CAN-ID `0x514` ab.
Im Log liefert `0x514` dem Display aktuellere Werte; direkte Antworten an den
ESP sind noch nicht verifiziert. Nur Antworten an den ESP werden für die
Fast-Zähler ausgewertet, nicht die Display-Antworten. Bleibt eine Antwort aus,
meldet der jeweilige Status ein unvollständiges Messpaar.

Die Fast-Zähler haben eigene gespeicherte Vergleichsstände und Statussensoren.
Beim ersten Start wird der aktuelle WP-Stand als Tageswert geschätzt; daher
können die absoluten Tageswerte von denen der bestehenden Sensoren abweichen.

## Abfragen und Tageswechsel

```mermaid
flowchart TD
    BOOT["ESP startet"] --> RESTORE["Gespeicherten Tageswert,<br/>WP-Zählerstand und Datum wiederherstellen"]
    RESTORE --> POLL["Wh und kWh anfragen"]
    TIMER["Regelmäßige Abfrage<br/>(Manager: 5 min, Fast: 1 min)"] --> CLEAR["Unvollständiges Paar melden;<br/>alte Teilantworten verwerfen"]
    CLEAR --> POLL
    POLL --> WAIT{"Beide Antworten<br/>eingetroffen?"}
    WAIT -- Nein --> TIMER
    WAIT -- Ja --> PAIR["Ein Wertepaar auswerten<br/>(siehe nächstes Diagramm)"]
    PAIR --> TIMER

    MIDNIGHT["00:00 Uhr SNTP-Zeit"] --> ZERO["ESP-Tageswert auf 0 setzen<br/>und sofort veröffentlichen"]
    ZERO --> KEEP["Letzten gültigen WP-Zählerstand behalten;<br/>angefangene Teilantworten verwerfen"]
    KEEP --> NEXT["Auf nächste Abfrage warten"]
    NEXT --> TIMER
```

## Auswertung eines Wertepaares

```mermaid
flowchart TD
    PAIR["Wh- und kWh-Antwort vorhanden"] --> TIME{"SNTP-Zeit gültig?"}
    TIME -- Nein --> WAIT["Paar verwerfen;<br/>nächste Abfrage abwarten"]
    TIME -- Ja --> DAY{"Gespeichertes Datum<br/>ist ein anderer Tag?"}
    DAY -- Ja --> MISSED["Verpassten Tageswechsel melden;<br/>Tageswert und Vergleichsstand zurücksetzen;<br/>0 veröffentlichen"]
    DAY -- Nein --> RAW["WP-Zählerstand berechnen:<br/>TAG_KWH × 1000 + TAG_WH in Wh"]
    MISSED --> RAW
    RAW --> BASE{"Gültiger Vergleichsstand<br/>vorhanden?"}
    BASE -- Nein --> FIRST{"Mitternacht ohne<br/>Vergleichsstand erlebt?"}
    FIRST -- Nein --> INIT["WP-Stand als Schätzung<br/>des Tageswerts übernehmen"]
    FIRST -- Ja --> INITZERO["WP-Stand als Vergleich speichern;<br/>Tageswert bleibt 0"]
    INIT --> PUBLISH["Tageswert in kWh veröffentlichen"]
    INITZERO --> PUBLISH
    BASE -- Ja --> COMPARE{"Neuer WP-Stand<br/>größer/gleich?"}
    COMPARE -- Ja --> DIFF["Differenz addieren;<br/>Vergleichsstand aktualisieren"]
    DIFF --> PUBLISH
    COMPARE -- Nein --> HOLD["Tageswert halten;<br/>Status 'Zaehler wird geprueft'"]
    HOLD --> LOW{"Stand höchstens 50 %<br/>des alten Vergleichsstands?"}
    LOW -- Nein --> WAIT["Vergleichsstand behalten;<br/>auf Erholung oder weitere Werte warten"]
    LOW -- Ja --> RISE{"Nächster vollständiger Stand<br/>steigt und bleibt im niedrigen Bereich?"}
    RISE -- Nein --> WAIT
    RISE -- Ja --> RESET["Reset als plausibel bestätigen;<br/>neuen Stand zum Tageswert addieren"]
    RESET --> PUBLISH
    WAIT --> PUBLISH
```

## Grenzen und Neustarts

- Jeder Rückgang hält zunächst den Tageswert und setzt den Diagnose-Textsensor
  `<Sensorname> Status` auf `Zaehler wird geprueft`. Ein Reset wird erst
  angenommen, wenn der neue Stand höchstens die Hälfte des vorherigen
  Vergleichsstands beträgt und ein weiterer vollständiger Stand ansteigt,
  während er niedrig bleibt. Der erste niedrige Stand allein wird nicht
  addiert. Kehrt der Zähler zum alten Vergleichsstand zurück, wird der Rückgang
  als Korrektur behandelt.
- Die Reset-Erkennung ist eine Plausibilitätsregel, kein Beweis: Ein fehlerhaftes
  Wertepaar mit anschließendem niedrigen Anstieg kann wie ein Reset aussehen.
  Umgekehrt bleibt ein echter Reset, dessen erster verfügbarer Stand über der
  Hälfte des alten Vergleichsstands liegt, zunächst ungeklärt. Während der
  Prüfung bleibt der veröffentlichte Tageswert stehen; der Statussensor macht
  die Unsicherheit in Home Assistant separat sichtbar.
- Ein zwischen zwei Abfragen liegender WP-Reset lässt sich nicht sekundengenau
  der Zeit vor oder nach Mitternacht zuordnen. Wird er erst nach Mitternacht
  sichtbar, zählt der neue WP-Stand zum neuen Tag und kann einen Vortagsanteil
  enthalten. Auch Zuwächse seit der letzten Abfrage vor Mitternacht können dem
  neuen Tag zugerechnet werden.
- Ein kleiner Rückgang, auch über eine kWh-Grenze, löst nicht sofort einen
  Reset aus. Der Vergleich bleibt bis zur Erholung beim letzten bestätigten
  Stand; dadurch kann die Aktualisierung des Tageswerts verzögert sein.
- Im vorhandenen Log fällt `WAERMEERTRAG_WW_TAG` von 3,390 auf 3,372 kWh,
  während `TAG_KWH` bei 3 bleibt. Die neue Regel hält den Tageswert bei diesem
  Rückgang und verrechnet erst wieder, wenn sich der Zähler erholt.
- Ein Reset, der zwischen zwei Abfragen stattfindet und bis zur nächsten
  Abfrage bereits wieder mindestens den alten kWh-Anteil erreicht, ist nicht
  erkennbar.
- Ein zeitlich vermischtes CAN-Antwortpaar kann trotz der Reset-Prüfung einen
  falschen Verlauf vortäuschen. Die Prüfung reduziert das Risiko, kann aber
  ohne Transaktionskennung oder atomare Messung keinen falschen Messwert
  vollständig ausschließen.
- Der Manager aktualisiert die Tageszähler im vorhandenen Log teilweise nur
  stündlich. Bei `0x514` wurden aktuellere Werte beobachtet; deren Abfrage durch
  den ESP und die Zuordnung an Tagesgrenzen sind noch nicht live verifiziert.
- Wh- und kWh-Antworten sind keine atomare Momentaufnahme. Sehr verspätete
  CAN-Antworten können einem späteren Abfrageintervall zugeordnet werden.
- Der Wh-Anteil wird auf den Bereich 0 bis 999 geprüft. Werte außerhalb dieses
  Bereichs werden verworfen und als `Wh-Anteil ungueltig` gemeldet.
- Tageswert, Datum, letzter gültiger WP-Stand, ein noch nicht geklärter
  Rückgang und der Tagesschätzungsstatus werden persistent gespeichert. Nach
  einem Neustart braucht der ESP gültige SNTP-Zeit und ein vollständiges
  Wertepaar. Fiel der ESP über Mitternacht aus,
  wird der aktuelle WP-Stand als Schätzung verwendet. Verzögerte
  Flash-Schreibvorgänge können bei Stromausfall die zuletzt gespeicherten Werte
  zurücksetzen.
- Läuft der ESP um Mitternacht nicht oder ist seine Zeit ungültig, kann das
  Nullsetzen nicht zu diesem Zeitpunkt ausgeführt werden.
- Ohne vorherigen WP-Stand wird der erste Stand als Schätzung verwendet. Wurde
  Mitternacht ohne Vergleichsstand erlebt, bleibt der Tageswert bei null und
  das erste Paar dient als Ausgangspunkt. Beim ersten Flash mit der neuen
  Logik kann die Übernahme des WP-Stands einen Sprung im Home-Assistant-Verlauf
  verursachen.
- Der veröffentlichte Sensor ist `total_increasing`; sein regulärer Rückgang
  auf null erfolgt zur SNTP-Mitternacht.
- Der Diagnose-Textsensor meldet `OK`, `Warte auf Messpaar`,
  `Messpaar unvollstaendig`, `Uhrzeit nicht synchron`,
  `Wh-Anteil ungueltig`,
  `Tageswert geschaetzt`, `Tag unvollstaendig`,
  `Reset plausibel erkannt` oder `Zaehler wird geprueft`. Er ist als
  Diagnose-Entität markiert; die Werte
  können in Home Assistant als separate Status-Zeitleiste neben dem
  Energieverlauf angezeigt werden.
