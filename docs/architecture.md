# Architektur

Verzeichnis: welche Klasse ist wofür zuständig. Vor jeder neuen Klasse hier nachsehen und Neues eintragen.

Abhängigkeiten gehen nur in eine Richtung: `Views` → `ViewModels` → `Skerry.Core`. Core kennt weder XAML noch die App.

## Skerry.Core (`src/Skerry.Core`, Namespace `skerry`)

| Datei | Aufgabe |
|---|---|
| `Platform/PlatformCapabilities` | Einzige Stelle, die nach der Windows-Version fragt. Aufrufer fragen nach einer Fähigkeit, nie nach einer Versionsnummer. |
| `Platform/Logger` | Schreibt das Protokoll, eine UTF-8-Datei pro Tag. Aus jedem Thread nutzbar. |
| `Platform/KnownFolders` | Pfade besonderer Ordner: Protokolle, Updates, Benutzerordner und Programmordner. |
| `Platform/ShellThread` | Eigener STA-Thread mit Nachrichtenschleife für Aufrufe an die Windows-Shell. |
| `Platform/MouseSettings` | Mausrad-Einstellung von Windows. |
| `Platform/Utf8` | Umwandlung zwischen UTF-8 und Windows-Text. |
| `Platform/Json` | JSON lesen, für Einstellungen und Antworten von GitHub. |
| `Platform/HttpsRequest` | Einzige Stelle mit Internetzugriff. Nur HTTPS, nur für Updates. |
| `Platform/ProgramStart` | Programme starten und auf ihr Ende warten. |
| `Platform/ProgramLayout` | Aufbau des fertigen Programmordners: `Skerry.exe` und daneben der Ordner `app`. |
| `Language/Texts` | Alle Texte der Oberfläche als eine Struktur, dazu eine Datei pro Sprache (`German.cpp`, `English.cpp` …). |
| `Language/Phrase` | Ein Text mit Platzhaltern. Fehlt in einer Übersetzung ein Text oder Platzhalter, bricht das Bauen ab. |
| `Language/Language` | Liste der Sprachen, Auswahl nach Einstellung oder Windows, `CurrentTexts()` für den Zugriff. |
| `Domain/VersionNumber` | Versionsnummer lesen und vergleichen. |
| `Updates/UpdateService` | Fragt GitHub nach der neuesten Version und lädt sie herunter, nur auf Klick. |
| `Updates/Release` | Liest die Antwort von GitHub und lehnt alles Unerwartete ab. |
| `Updates/CheckedFile` | Schreibt eine neue Datei und prüft ihre SHA-256-Prüfsumme. |
| `Updates/UpdateInstaller` | Tauscht die Programmdateien aus und legt sie bei Fehlern zurück. |
| `Updates/StartOptions` | Startparameter, mit denen sich alte und neue Version beim Update gegenseitig starten. |
| `Domain/Result`, `Domain/FileError` | Rückgabewert mit erwartbarem Fehler. `FileError` übersetzt als einzige Stelle Windows-Fehlercodes. |
| `Domain/FolderPath` | Geprüfter, vollständiger Ordnerpfad. Versteht Eingaben der Adressleiste. `ToExtendedPath` hebt die Längengrenze auf, `IsSamePath` vergleicht Pfade wie Windows, `NameIn` liefert den letzten Teil. |
| `Domain/FileItem` | Ein Eintrag eines Ordners. |
| `Domain/SortOrder` | Sortierung: Ordner zuerst, Zahlen natürlich (2 vor 10). |
| `Domain/NavigationHistory` | Besuchte Ordner für Zurück und Vorwärts. |
| `Domain/PinnedFolder` | Ein Ordner im Schnellzugriff: Name und Pfad. |
| `Domain/FileItemFormatter` | Größe, Datum und Typ eines Eintrags als Text, dazu die Beschreibung der Auswahl für die Fußzeile. |
| `FileSystem/DirectoryReader` | Liest einen Ordner. Blockiert, daher nie im UI-Thread aufrufen. |
| `FileSystem/DirectoryWatcher` | Meldet, dass sich in einem Ordner etwas geändert hat, egal durch welches Programm. |
| `Domain/DropAction` | Entscheidet beim Ablegen zwischen Kopieren und Verschieben. |
| `Domain/EntryGrid` | Lage der Einträge im Raster, für den Auswahlrahmen und das Ablegen. |
| `Domain/FileName` | Regeln für Dateinamen, dazu der Vergleich für die Suche. |
| `FileSystem/DriveReader` | Laufwerke und in Windows verbundene Netzwerkorte auflisten und ihren Speicherplatz lesen. Durchsucht nie das Netzwerk. |
| `Operations/FileOperationService` | Einzige Stelle, die Dateien verändert: kopieren, verschieben, umbenennen, löschen, Ordner anlegen, rückgängig. |
| `Operations/OperationRecorder` | Zeichnet auf, was Windows bei einem Vorgang wirklich getan hat, und bricht ab, bevor etwas ungefragt endgültig gelöscht wird. Nur `FileOperationService` benutzt ihn. |
| `Shell/FileClipboard` | Dateien ausschneiden, kopieren und einfügen, auch im Austausch mit dem Explorer. |
| `Shell/FileDragging` | Zieht Dateien mit der Maus zu Skerry selbst oder anderen Programmen. |
| `Shell/ThumbnailLoader` | Lädt und skaliert ein Vorschaubild oder Symbol. Kleine Bilder mit harten Kanten. Bilder liest Skerry selbst, den Rest liefert Windows. |
| `Shell/ThumbnailService` | Hintergrund-Threads, Reihenfolge (neueste Anfrage zuerst) und Cache für Vorschaubilder. Langsame Vorschauen haben eigene Threads. |
| `Shell/FileLauncher` | Öffnet Dateien im Standardprogramm, dazu die Windows-Dialoge „Öffnen mit“ und „Eigenschaften“. |
| `Shell/ShellContextMenu` | Klassisches Windows-Menü mit den Einträgen anderer Programme. |
| `Shell/ShellItems` | Übersetzt Pfade in die Objekte der Windows-Shell. |
| `Shell/QuickAccessService` | Liest die angehefteten Ordner aus dem Schnellzugriff von Windows, zum Importieren. Ändert dort nichts. |
| `Settings/SettingsStore` | Liest und schreibt `settings.json`. Unbekannte Einträge bleiben erhalten. |

## Skerry.App (`src/Skerry.App`)

| Datei | Aufgabe |
|---|---|
| `App.xaml` | Programmstart: baut die Dienste, öffnet das Hauptfenster, meldet Startfehler. |
| `Composition/AppServices` | Erzeugt alle langlebigen Dienste einmal beim Start. Klassen erhalten nur die Dienste, die sie brauchen. |
| `Composition/ErrorReporter` | Grenze für unerwartete Fehler: protokollieren und anzeigen. `Guard` umschließt Befehle und Ereignisse der Oberfläche, `Handler` macht daraus einen Ereignis-Handler einer Ansicht. |
| `Composition/UiThread` | `PostToUiThread` bringt Ergebnisse von Hintergrund-Threads in den UI-Thread. |
| `Composition/ProgramLanguage` | Setzt beim Start die Sprache für Skerry, Windows-Dialoge und WinUI. |
| `Composition/UpdateInstallation` | Installiert diese Version über eine andere. Läuft statt des Hauptfensters. |
| `Composition/UserSettings` | Die Einstellungen zur Laufzeit. Gemeinsam genutzt, speichert Änderungen gesammelt kurz danach und beim Schließen. |
| `ViewModels/ViewOptions` | Gewählte Ansicht (Kacheln, Liste, Details) und Kachelgröße. |
| `ViewModels/MenuOptions` | Welche Einträge des Rechtsklickmenüs der Benutzer sehen will. |
| `ViewModels/UpdateViewModel` | Schritte eines Updates (suchen, laden, installieren) für die Einstellungen. Gehört zum Programm, damit ein Download beim Schließen der Seite weiterläuft. |
| `ViewModels/FolderViewModel` | Zustand der Ordneransicht: Navigation, Laden, Sortierung, Meldungen, Vorschaubilder der sichtbaren Einträge. |
| `ViewModels/FileOperationsViewModel` | Auswahl, Zwischenablage und Rückgängig. Startet Dateivorgänge und meldet ihr Ergebnis. |
| `ViewModels/FolderTabs` | Die offenen Tabs. Jeder hat eigenen Ordner, Auswahl, Suche und Befehle, Rückgängig gilt für alle gemeinsam. |
| `ViewModels/FileItemViewModel` | Ein Eintrag, wie die Oberfläche ihn anzeigt. |
| `ViewModels/SidebarViewModel` | Der eigene Schnellzugriff von Skerry (anheften, lösen, sortieren, aus Windows importieren), die Ordner von „Dieser PC“ und die Laufwerke, dazu `PinnedFolderViewModel` und `DriveViewModel` für je einen Eintrag. |
| `ViewModels/TargetActions` | Aktionen für ein Ziel (Auswahl, Kachel der Seitenleiste oder offener Ordner), die keine Dateien ändern: öffnen, anheften, Pfad kopieren, Eigenschaften. |
| `ViewModels/ShortcutText` | Tastenkürzel als Text, mit den Tastennamen der Sprache. |
| `ViewModels/CommandRegistry` | Alle Befehle mit Name, Symbol, Tastenkürzel und Bedingung. `ForTarget` liefert einen Befehl für ein anderes Ziel als die Auswahl. Knöpfe, Menüs und Tasten verweisen nur darauf. |
| `Views/MainWindow` | Hauptfenster. Verbindet Fensterrahmen, Tabs und Seitenleiste und zeigt die Ordneransicht des aktiven Tabs. Dessen Adressleiste, die Suche und die Knöpfe „Ansicht“ und „Einstellungen“ stehen in der Titelleiste. |
| `Views/AddressBarView` | Navigation und Adressfeld. Jeder Tab hat eine eigene. |
| `Views/SearchView` | Suchfeld in der Titelleiste. Gilt für den aktiven Tab. Wird breiter, solange es benutzt wird. |
| `Views/TabStripView` | Zeile mit den Tabs, nur ab zwei Tabs sichtbar. |
| `Views/FolderView` | Ein Tab: Ordnerinhalt und Fußzeile, dazu Tastenkürzel und Meldungen. Seine Adressleiste (`Toolbar`) zeigt `MainWindow` in der Titelleiste. |
| `Views/ContextMenu` | Legt fest, welche Befehle ein Rechtsklick auf Einträge, freie Fläche oder Seitenleiste anbietet. |
| `Views/FolderItemsView` | Die Einträge eines Ordners in allen drei Ansichten, mit Spaltenköpfen. |
| `Views/ViewOptionsView` | Auswahl von Ansicht, Kachelgröße und Sortierung. |
| `Views/SidebarView` | Seitenleiste mit drei Abschnitten, die sich einklappen lassen. Zeigt den Schnellzugriff in der Form, die in den Einstellungen gewählt ist. |
| `Views/EntryDragging` | Zieht Dateien aus der Liste und entscheidet, wo in einem Eintrag das möglich ist. |
| `Views/DetailsColumns` | Welche Spalten der Detailansicht genug Platz haben. |
| `Views/SettingsView` | Seite mit den Einstellungen und „Über Skerry“. Liegt an der Stelle des aktiven Tabs, der solange pausiert. |
| `Views/AppearanceView` | Auswahl von Farbstil, eigenen Farben und Hell/Dunkel, Teil der Einstellungen. |
| `Views/QuickAccessView` | Form des Schnellzugriffs und die Listen zum Aufräumen und Importieren, Teil der Einstellungen. |
| `Views/WindowShadow` | Eigener Fensterschatten unter Windows 10, aus vier schmalen Fenstern. Nur `WindowFrame` benutzt ihn. |
| `Views/WindowFrame` | Ersetzt Titelleiste und Rahmen von Windows. Einzige Stelle der App mit Fenster-Handles. |
| `Views/TransparentBackdrop` | Durchsichtiger Fensterhintergrund, nötig für runde Fensterecken unter Windows 10. |
| `Controls/WindowTitleBar` | Aussehen der Leiste oben mit Titel und Fensterknöpfen. `WindowFrame` verbindet sie mit dem Fenster. |
| `Controls/WheelScrolling` | Schnelles Scrollen mit dem Mausrad, für alle scrollbaren Bereiche, mit einstellbarer Geschwindigkeit. |
| `Controls/TileReordering` | Kacheln per Maus oder Strg+Umschalt+Pfeil umsortieren. |
| `Controls/CommandButton` | Macht aus einem Knopf einen Symbolknopf für einen Befehl. |
| `Controls/CommandMenu` | Baut ein Menü im Skerry-Design. Der gewählte Befehl läuft erst, wenn das Menü zu ist. |
| `Controls/InstantToolTip` | Zeigt einen Tooltip ohne Wartezeit. |
| `Controls/MiddleClick` | Mittlere Maustaste, etwa zum Öffnen und Schließen von Tabs. |
| `Controls/RenameBox` | Eingabefeld für einen neuen Namen. |
| `Controls/DeletionQuestion` | Rückfrage vor dem endgültigen Löschen. |
| `Controls/FileDrag` | Dateien ablegen, auch von anderen Programmen. |
| `Controls/SelectionRectangle` | Einträge mit einem Rahmen auswählen, der mit der Maus aufgezogen wird. |
| `Controls/ItemsFocus` | Tastaturfokus in einer Liste, deren Einträge sich ändern. |
| `Controls/RepeaterElements` | Findet den Eintrag zu einem Element oder einer Position in einem `ItemsRepeater` und misst das Raster. |
| `Controls/SwitchButton` | Zeile mit Name und Schalter. |
| `Controls/ChoiceButton` | Auswahlfeld, das wie eine Kachel aussieht. |
| `Themes/ThemeResource` | Zugriff auf Größen und Stile aus `Themes`, wenn der Code sie braucht. |
| `Themes/ColorStyles` | Farbwerte aller Farbstile. Reine Daten: Ein neuer Stil ist nur ein neuer Eintrag, die Tests prüfen ihn automatisch. `CreatePalette` leitet aus vier selbst gewählten Farben alle übrigen ab. |
| `Themes/ThemeService` | Einzige Stelle, die Farben umschaltet. Füllt die Pinsel aus `Colors.xaml` und merkt sich die Wahl in `UserSettings`. |
| `Themes/Colors.xaml` | Pinsel nach Bedeutung, ohne Farbwerte. Nur der Kontrastmodus ist hier festgelegt, er kommt von Windows. |
| `Themes/Metrics.xaml` | Größen, Abstände, Radien, Schriften. |
| `Themes/IconButton.xaml` | Aussehen aller Knöpfe, die nur ein Symbol zeigen (Fenster, Werkzeugleiste). |
| `Themes/Tile.xaml`, `Themes/Sidebar.xaml`, `Themes/Choice.xaml`, `Themes/ColumnHeader.xaml`, `Themes/Dialog.xaml`, `Themes/Menu.xaml`, `Themes/Settings.xaml` | Aussehen und Zustände der Kacheln, der Seitenleiste, der Auswahlfelder, der Spaltenköpfe, der Dialoge, der Menüs und der Einstellungen. |
| `ProgramVersion.h` | Einzige Stelle für die Versionsnummer. |
| `Skerry.rc` | Programmsymbol und Versionsangaben der `.exe`. Quelle des Symbols ist `assets/icons/app/skerry.svg`, die `.ico` daneben ist daraus erzeugt (16 bis 256 Pixel). |
| `Themes/IconProvider` | Einzige Stelle, die Icon-Dateien kennt. Ordnet auch Dateitypen ihre Icons zu. Neue Icons zusätzlich in `Skerry.App.vcxproj` eintragen. |

### Sprachen

Kein Text für den Benutzer steht direkt im Code oder XAML, alles kommt aus `CurrentTexts()`. Die Sprache gilt für den ganzen Prozess und steht nach dem Start fest. Das ist die einzige Ausnahme von der Regel „kein globaler Zustand“: Sonst müsste jede Klasse, die eine Fehlermeldung erzeugt, die Texte übergeben bekommen. Eine neue Wahl in den Einstellungen gilt deshalb ab dem nächsten Start.

Ohne Wahl richtet sich Skerry nach Windows, sonst gilt Englisch. Protokoll und Namen von Vorgängen (`Guard`) sind immer englisch.

Neue Sprache: eine Datei neben `German.cpp` anlegen, sie in `Texts.h`, `Language.cpp` und `Skerry.Core.vcxproj` eintragen und in `package.ps1` den Sprachordner von WinUI ergänzen.

### Wie das Fenster ohne Rahmen funktioniert

`WindowFrame` dehnt die Inhaltsfläche über das ganze Fenster aus (`WM_NCCALCSIZE`). Der Fensterstil bleibt unverändert, deshalb funktionieren Schatten, Andocken und Systemmenü weiter. Über `InputNonClientPointerSource` erfährt Windows, welche Flächen Titelleiste, Rand oder Maximieren-Knopf sind. Alles in `WindowTitleBar.Center` und `WindowTitleBar.Tools` ist als `Passthrough` eingetragen und bleibt normal bedienbar.

Runde Ecken: Windows 11 rundet selbst. Unter Windows 10 ist das Fenster durchsichtig, und nur die abgerundete Fläche in `MainWindow` wird gemalt. Windows legt hinter durchsichtige Stellen aber immer eine getönte Scheibe, und sein Schatten bringt einen eckigen Rahmen mit. Deshalb bekommt das Fenster eine abgerundete Form (`SetWindowRgn`), und `WindowShadow` zeichnet den Schatten. Maximiert und angedockt sind die Ecken eckig, die Form wird dann rechteckig statt entfernt: Sonst zeigt Windows 10 den Inhalt im Vollbild um die Rahmenbreite versetzt. Sie deckt nur die Inhaltsfläche ab, denn ein maximiertes Fenster ragt über den Bildschirm hinaus und wäre sonst auf Nachbarmonitoren und der Taskleiste zu sehen. Weil die Form außen Greiffläche kostet, zählen nahe der Ecken auch die Ränder als Ecke (`WindowFrame::ConnectCorners`).

Während der Benutzer das Fenster verschiebt oder in der Größe ändert, passt `WindowFrame` Form und Eckbereiche nicht an, sondern erst beim Loslassen. Der Schatten besteht aus vier Streifen statt einer großen Fläche. Beides hält das Ändern der Größe flüssig.

`AppWindow` und `InputNonClientPointerSource` unterstützen keine schwachen Referenzen. `winrt::auto_revoke` stürzt bei ihnen ab, ihre Ereignisse werden daher in `WindowFrame::Disconnect` abgemeldet.

Beim Start hält `WindowFrame::HideUntilDrawn` das Fenster unsichtbar (`DWMWA_CLOAK`), bis die Oberfläche einmal gezeichnet ist. Sonst wären kurz ein leeres Fenster und einzelne Teile zu sehen.

### Wie ein Ordner geladen wird

`FolderViewModel` leert die Liste, liest und sortiert im Hintergrund und kehrt in den UI-Thread zurück. Ein Ordnerwechsel bricht den laufenden Vorgang über `std::stop_token` ab. Vorschaubilder haben nur Einträge auf dem Bildschirm: `FolderItemsView` meldet, welche erscheinen und verschwinden.

### Wie ein Vorschaubild entsteht

Vorschauen von 3D-Modellen, Rohfotos und neuen `.exe`-Dateien dauern bis zu mehreren Sekunden, und Windows lässt alle Dateien hinter ihnen warten. `ThumbnailService` hat deshalb zwei Gruppen von Threads:

1. Die schnelle liefert Bilder (liest Skerry selbst), von Windows gespeicherte Vorschauen und für alles andere sofort das Symbol des Dateityps.
2. Die langsame lädt danach die richtige Vorschau, die das Symbol ersetzt.

Dateien, die nur in der Cloud liegen, behalten das Symbol, damit sie nicht heruntergeladen werden.

### Schnellzugriff

Skerry führt eine eigene Liste in `settings.json` (`pinnedFolders`). Fehlt der Eintrag, übernimmt `SidebarViewModel` beim Start einmal die Ordner aus Windows. Danach sind beide Listen unabhängig.

`FolderItemsView` tauscht die Einträge erst aus, wenn der Fokus sie verlassen hat (`ItemsFocus::RunWithoutFocus`). Der `ItemsRepeater` hält das Element mit dem Fokus fest und würde es sonst mit altem Inhalt und alter Vorlage weiterverwenden.

### Änderungen durch andere Programme

`DirectoryWatcher` meldet nur, dass sich etwas geändert hat, nicht was. Skerry liest den Ordner dann neu und ändert nur die Unterschiede. So kann keine Liste von Änderungen überlaufen, und viele Änderungen kurz nacheinander lösen nur ein Lesen aus.

Solange ein Ordner beobachtet wird, lässt Windows die Ordner darüber nicht umbenennen. Deshalb beobachtet nur der aktive Tab. Die anderen lesen neu, sobald sie wieder sichtbar werden (`FolderViewModel::Pause` und `Resume`).

### Wie Dateien verändert werden

`FileOperationsViewModel` ruft `FileOperationService` auf, der auf einem eigenen `ShellThread` arbeitet, damit langes Kopieren Vorschaubilder und Seitenleiste nicht aufhält. Fortschritt und Fragen bei gleichen Namen zeigt Windows selbst. Danach liest `FolderViewModel::Reload` den Ordner neu und ändert nur, was sich unterscheidet. Bildlauf, Vorschaubilder und Auswahl bleiben so erhalten.

### Ziehen und Auswählen mit der Maus

Ob ein Ablegen kopiert oder verschiebt, entscheidet `ChooseDropAction` in Core. Verschieben erledigt immer Skerry selbst. Dem Quellprogramm wird deshalb **kein** Verschieben gemeldet: Es würde die Originale sonst zusätzlich löschen, womöglich bevor sie angekommen sind.

Das Ziehen beginnt WinUI, dann übernimmt `DragFiles` in Core mit der Funktion von Windows. WinUI verrät anderen Programmen nicht, welche Maustaste gedrückt ist. Der Explorer fragt dann bei jedem Ablegen mit einem Menü nach.

Während `ItemsView` Einträge verliert, kann das Lesen seiner Auswahl fehlschlagen. `FolderItemsView::ChangeSelection` liest sie deshalb erst, wenn alle Änderungen fertig sind.

In Listen und Details zieht der Name die Datei, der freie Platz daneben den Auswahlrahmen. WinUI prüft `CanDrag` beim Drücken der Taste, `EntryDragging::Prepare` setzt es daher schon vorher, wenn die Maus über den Eintrag fährt.

Der Rahmen erfasst auch Einträge, die aus dem Bild gescrollt sind und kein Element mehr haben. `EntryGrid` berechnet ihre Lage. Die Abstände werden an sichtbaren Einträgen gemessen, weil WinUI die Werte aus `Metrics.xaml` rundet.

### Suche

`FolderViewModel::Search` filtert die Namen im offenen Ordner, ohne Unterordner. Ein Ordnerwechsel leert die Suche, in Skerry angelegte oder eingefügte Dateien ebenfalls, damit sie sichtbar sind.

Tastenkürzel für Dateien (`Command::isForFiles`) gelten nicht, solange der Benutzer tippt oder ein Dialog offen ist. Sonst würde Entf in der Adressleiste Dateien löschen.

### Updates

Jeder Schritt braucht einen Klick: suchen, herunterladen, installieren. Eine laufende `.exe` lässt sich nicht ersetzen, deshalb installiert die neue Version sich selbst:

1. Skerry lädt das Zip nach `%LOCALAPPDATA%\Skerry\updates`, prüft es gegen die Prüfsumme von GitHub und entpackt es mit `tar.exe` von Windows.
2. Es startet die neue `app\Skerry.exe` von dort mit `--install-update` und beendet sich.
3. Die neue Version wartet darauf, verschiebt die alten Dateien in den Unterordner „Previous version“, kopiert sich an deren Stelle und legt den Unterordner in den Papierkorb. Geht etwas schief, kommen die alten Dateien zurück.
4. Sie startet Skerry am gewohnten Ort mit `--updated`. Dieses räumt den Download weg.

Ausgetauscht werden nur Einträge aus `app\package-contents.txt`, der Liste von `package.ps1`, also `Skerry.exe` und der Ordner `app`. Eigene Dateien daneben bleiben. Der Ordner `app` wird als Ganzes ersetzt. Ohne diese Liste, etwa bei selbst gebauten Versionen, bietet Skerry keine Installation an.

Für ein Release: Version in `ProgramVersion.h` erhöhen, `package.ps1` ausführen, auf GitHub ein Release mit dem Tag `v` + Version anlegen und das Zip unverändert anhängen.

### Klassisches Windows-Menü

`ShellContextMenu` läuft auf einem eigenen `ShellThread` mit unsichtbarem Fenster, weil der Thread beschäftigt ist, solange das Menü offen ist. Erweiterungen anderer Programme laufen dabei im Prozess von Skerry und können ihn abstürzen lassen. Kommt das vor, wandert das Menü in einen Hilfsprozess.

Die Shell liefert Farben ohne eingerechnete Deckkraft (gemessen unter Windows 10). `ThumbnailLoader` rechnet sie um, weil WinUI das erwartet.

## Skerry.Launcher (`src/Skerry.Launcher`)

Die kleine `Skerry.exe`, die im fertigen Programmordner neben `app` liegt. Sie startet `app\Skerry.exe` und beendet sich. Fehlt der Ordner, erklärt sie, dass das Zip vollständig entpackt werden muss. Sie übersetzt die wenigen nötigen Dateien aus Core selbst, weil sie ohne C++-Laufzeit auskommen muss. Beim Entwickeln wird sie nicht gebraucht, `run.ps1` startet Skerry direkt.

## Tests (`tests/Skerry.Core.Tests`)

CppUnitTest aus Visual Studio, gebaut mit AddressSanitizer.

| Datei | Aufgabe |
|---|---|
| `TestFolder` | Frischer Ordner unter `%TEMP%\SkerryTest`, der sich selbst aufräumt. Einzige Stelle, die direkt löschen darf. |

## Bauen

| Datei | Aufgabe |
|---|---|
| `build.ps1`, `test.ps1`, `run.ps1` | Bauen, testen, starten. |
| `package.ps1` | Baut von Grund auf und legt den fertigen Programmordner samt Zip unter `build/Package` ab. Dazu gehören die Visual-C++-Laufzeit und alle Lizenztexte. Von den Sprachordnern von WinUI bleiben nur die der Sprachen von Skerry. |
| `scripts/VisualStudio.ps1` | Findet Visual Studio und ruft MSBuild auf. |
| `Directory.Build.props` | Ausgabeordner, Pakete und Windows-SDK für alle Projekte. |
| `Cpp.Common.props` | Compiler- und Linkerregeln für alle Projekte. |

Alle Ausgaben liegen unter `build/`, NuGet-Pakete unter `packages/`. Die `packages.lock.json` halten die Paketversionen fest und gehören ins Repository.

Festlegung: COM-Zeiger sind in Core `wil::com_ptr`, da Core kein C++/WinRT benutzt, und in der App `winrt::com_ptr`.
