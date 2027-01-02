<!-- Aus privacy.toml gebaut. Dort ändern, dann privacy_facts.py --write aus ANTfrastructure starten. -->

# Datenschutzerklärung für AccelerANTgine

Für das installierte Programm, die C++-Bibliothek und das Python-Paket. Stand: 2. Januar 2027. [English](PRIVACY.md)

**Kurz gesagt:** AccelerANTgine arbeitet auf deinem eigenen Gerät. Es gibt kein Konto und keine Werbung, und mir wird nichts gesendet.
Bilder verlassen das Gerät nur, wenn du eine Übertragung startest. Ein Baustein von Microsoft unter Windows kann
[an Microsoft berichten](#verbindungen-zu-anderen-firmen).

Verantwortlich: Jonas Heinle, [contact@jonasheinle.de](mailto:contact@jonasheinle.de)

## Womit es arbeitet

| Daten | Was damit geschieht |
| --- | --- |
| Kamerabilder, Videos und Fotos | Es sucht darin nach Menschen, Tieren und Gegenständen, auf deinem Gerät. Es speichert sie nicht. |
| Was es gefunden hat | Wird angezeigt und nur in eine Datei geschrieben, die du angibst. |
| Eine Übertragung, die du startest | Das Bild geht verschlüsselt an alle, die die Übertragung öffnen. Sie finden sich über den Vermittlungsserver, den du angibst; ohne Angabe ist es dein eigenes Gerät. Wer diesen Server erreicht, kann zusehen. |
| Texte für ein Sprachmodell | Das Modell läuft auf deinem Gerät. Fragen und Antworten werden nicht gespeichert. |
| Eine Liste der Medien-Bausteine (Linux) | Liegt für einen schnelleren Start in `~/.cache/kataglyphis-gstreamer`. Sie enthält nichts über dich. |

## Verbindungen zu anderen Firmen

### Microsoft

- Wann: Unter Windows nutzt die Erkennung auf der Grafikkarte DirectML von Microsoft. Microsoft hat darin einen Nutzungsbericht eingebaut.
- Sie bekommt: Technische Daten zur Nutzung, zum Beispiel Grafikkarte und Fehler. Laut Lizenz von Microsoft kannst du vieles davon abschalten, aber nicht alles. Die Windows-Einstellungen stehen unter *Einstellungen → Datenschutz und Sicherheit → Diagnose und Feedback*. Ich bekomme sie nicht.
- [Ihre Datenschutzerklärung](https://aka.ms/privacy)

### Google

- Wann: Du startest eine Übertragung mit Version 0.0.7 oder älter. Dein Gerät fragt einen Server von Google nach seiner eigenen öffentlichen Adresse. Neuere Versionen fragen keinen Server, außer du gibst einen an.
- Sie bekommt: Die IP-Adresse. Keine Bilder.
- [Ihre Datenschutzerklärung](https://policies.google.com/privacy)

Jede Firma behandelt diese Daten nach ihrer eigenen Datenschutzerklärung.

## Deine Daten löschen

Lösche die Dateien, die du hast schreiben lassen. Unter Linux lösche auch `~/.cache/kataglyphis-gstreamer`.

## Deine Rechte

Ich bekomme von dem Programm keine Daten. Deshalb habe ich keine, die ich zeigen, berichtigen oder
löschen könnte. Wenn du mir schreibst, nutze ich deine Nachricht nur für die Antwort. Bei Fragen,
oder wenn hier etwas nicht stimmt, schreib an die Adresse oben. Du kannst dich auch bei einer
Datenschutzbehörde beschweren.

## Änderungen

Eine neue Fassung dieser Seite ersetzt diese. Der
[Verlauf](https://github.com/Kataglyphis/AccelerANTgine/commits/develop/PRIVACY.de.md) zeigt jede Änderung.
