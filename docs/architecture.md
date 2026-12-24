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
| `Platform/HttpsRequest` | Einzige Stelle mit Internetzugriff. Nur HTTPS, nur für Updates und die Symbole von Webseiten im Hub. |
| `Platform/ProgramStart` | Programme starten und auf ihr Ende warten. |
| `Platform/EmbeddedProgram` | Der Programmordner, der in der einzelnen `.exe` steckt: finden und auspacken. |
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
| `Domain/PathMap` | Etwas, das der Benutzer für einzelne Ordner gewählt hat. Vergleicht Pfade wie Windows und zieht beim Umbenennen mit. |
| `Domain/FolderArrangement`, `Domain/FolderLook` | Ansicht und Sortierung eines Ordners; Farbe, Symbol oder eigenes Bild eines Ordners. |
| `Domain/FolderDrawing` | Färbt die Ordnerzeichnung (SVG) um und setzt ein Symbol darauf. |
| `Domain/HubItem`, `Domain/HubGrid` | Eine Kachel des Hubs; Lage aller Kacheln im Raster, der Reihe nach oder frei. |
| `Domain/TypeAhead` | Findet den Eintrag, der mit den getippten Buchstaben beginnt. |
| `Domain/FileItemFormatter` | Größe, Datum und Typ eines Eintrags als Text, dazu die Beschreibung der Auswahl für die Fußzeile. |
| `FileSystem/DirectoryReader` | Liest einen Ordner. Blockiert, daher nie im UI-Thread aufrufen. |
| `FileSystem/DirectoryWatcher` | Meldet, dass sich in einem Ordner etwas geändert hat, egal durch welches Programm. |
| `FileSystem/TextStart` | Liest den Anfang einer Textdatei für die Vorschau. |
| `FileSystem/FolderSearch` | Sucht einen Namen in einem Ordner mit allen Unterordnern. Meldet Treffer in Portionen und zählt, was sich nicht lesen ließ. |
| `Domain/DropAction` | Entscheidet beim Ablegen zwischen Kopieren und Verschieben. |
| `Domain/EntryGrid` | Berechnet, wo die Einträge eines Ordners liegen, auch die außerhalb des Bildschirms. |
| `Domain/FileName` | Regeln für Dateinamen, dazu der Vergleich für die Suche. |
| `Domain/BatchNames` | Neue Namen für mehrere Einträge und eine Reihenfolge, in der keiner auf einen noch belegten Namen trifft. |
| `Domain/SectionHeights` | Verteilt die Höhe der Seitenleiste auf ihre Abschnitte. |
| `FileSystem/DriveReader` | Laufwerke und in Windows verbundene Netzwerkorte auflisten und ihren Speicherplatz lesen. Durchsucht nie das Netzwerk. |
| `Operations/FileOperationService` | Einzige Stelle, die Dateien verändert: kopieren, verschieben, umbenennen, löschen, Ordner anlegen, rückgängig. |
| `Operations/OperationRecorder` | Zeichnet auf, was Windows bei einem Vorgang wirklich getan hat, und bricht ab, bevor etwas ungefragt endgültig gelöscht wird. Nur `FileOperationService` benutzt ihn. |
| `Shell/FileClipboard` | Dateien ausschneiden, kopieren und einfügen, auch im Austausch mit dem Explorer. |
| `Shell/ThumbnailLoader` | Lädt und skaliert ein Vorschaubild oder Symbol. Kleine Bilder mit harten Kanten. Bilder liest Skerry selbst, den Rest liefert Windows. |
| `Shell/ThumbnailService` | Hintergrund-Threads, Reihenfolge (neueste Anfrage zuerst) und Cache für Vorschaubilder. Langsame Vorschauen haben eigene Threads. |
| `Shell/DesktopWallpaper` | Hintergrundbild des Desktops je Monitor, verkleinert und weichgezeichnet. |
| `Shell/FileLauncher` | Öffnet Dateien im Standardprogramm, dazu die Windows-Dialoge „Öffnen mit“ und „Eigenschaften“. |
| `Shell/ShellContextMenu` | Klassisches Windows-Menü mit den Einträgen anderer Programme. |
| `Shell/ShellItems` | Übersetzt Pfade in die Objekte der Windows-Shell. |
| `Shell/QuickAccessService` | Liest die angehefteten Ordner aus dem Schnellzugriff von Windows, zum Importieren. Ändert dort nichts. |
| `Shell/HubSources` | Quellen für den Hub: Desktop, zuletzt verwendete Dateien und das Ziel eines Pfads. |
| `Shell/IconStore` | Kopien eigener Symbole unter `%LOCALAPPDATA%\Skerry\icons`, verkleinert und als PNG. |
| `Shell/ExplorerShortcut` | Win+E auf Skerry umleiten und zurück, nur für den aktuellen Benutzer. Einträge anderer Programme bleiben unberührt. |
| `Shell/FileChooser` | Windows-Dialoge zum Auswählen von Dateien und Ordnern. |
| `Websites/WebAddress` | Prüft die Adresse einer Webseite. Etwas anderes, etwa ein Programm, lässt sich damit nicht öffnen. |
| `Websites/PageHead` | Findet in einer Webseite die Adressen ihrer Symbole und ihren Namen. |
| `Websites/WebsiteDetails` | Lädt Symbol und Namen einer Webseite, nur beim Anlegen oder Ändern der Kachel und nur von dieser Webseite. |
| `Settings/SettingsStore` | Liest und schreibt `settings.json`. Unbekannte Einträge bleiben erhalten. Beim Speichern wird nur geschrieben, was sich geändert hat, damit sich mehrere Fenster nicht gegenseitig überschreiben. |

## Skerry.App (`src/Skerry.App`)

| Datei | Aufgabe |
|---|---|
| `App.xaml` | Programmstart: baut die Dienste, öffnet das Hauptfenster, meldet Startfehler. |
| `Composition/AppServices` | Erzeugt alle langlebigen Dienste einmal beim Start. Klassen erhalten nur die Dienste, die sie brauchen. |
| `Composition/ErrorReporter` | Grenze für unerwartete Fehler: protokollieren und anzeigen. Die Meldung läuft in einem eigenen Thread, weil ein Fehler mitten im Layout auftreten kann. `Guard` umschließt Befehle und Ereignisse der Oberfläche, `Handler` macht daraus einen Ereignis-Handler einer Ansicht. |
| `Composition/UiThread` | `PostToUiThread` bringt Ergebnisse von Hintergrund-Threads in den UI-Thread. |
| `Composition/ProgramLanguage` | Setzt beim Start die Sprache für Skerry, Windows-Dialoge und WinUI. |
| `Composition/UpdateInstallation` | Installiert diese Version über eine andere. Läuft statt des Hauptfensters. |
| `Composition/UserSettings` | Die Einstellungen zur Laufzeit. Gemeinsam genutzt, speichert Änderungen gesammelt kurz danach und beim Schließen. War die Datei beim Start gesperrt, wird sie nicht überschrieben. |
| `ViewModels/ViewOptions` | Alle Größen, die der Benutzer ändern kann (`SizeKind`: Kacheln, Zeilen, Seitenleiste, Hub und weitere). |
| `ViewModels/FolderArrangements` | Ansicht und Sortierung je Ordner, oder für alle gemeinsam, wenn das Merken abgeschaltet ist. |
| `ViewModels/FolderLooks` | Farbe und Symbol je Ordner. Liefert das passende Icon. |
| `ViewModels/HubViewModel` | Die Kacheln des Hubs: anlegen, ändern, sortieren, platzieren, auf Seiten verteilen, aus dem Desktop übernehmen. Der Bearbeitungsmodus merkt sich den alten Stand zum Verwerfen. |
| `ViewModels/ThumbnailBitmap` | Macht aus einem Vorschaubild ein Bild für XAML. |
| `ViewModels/MenuOptions` | Welche Einträge des Rechtsklickmenüs der Benutzer sehen will. |
| `ViewModels/WindowParts` | Welche Teile des Fensters der Benutzer sehen will. |
| `ViewModels/HiddenEntries` | Liste ausgeblendeter Dinge in den Einstellungen, für `MenuOptions` und `WindowParts`. |
| `ViewModels/UpdateViewModel` | Schritte eines Updates (suchen, laden, installieren) für die Einstellungen. Gehört zum Programm, damit ein Download beim Schließen der Seite weiterläuft. |
| `ViewModels/FolderViewModel` | Zustand der Ordneransicht: Navigation, Laden, Sortierung, Meldungen, Vorschaubilder der sichtbaren Einträge. |
| `ViewModels/FileOperationsViewModel` | Auswahl, Zwischenablage und Rückgängig. Startet Dateivorgänge und meldet ihr Ergebnis. |
| `ViewModels/FilePreview` | Lädt die große Vorschau einer Datei: Bild oder Anfang des Textes. Inhalte aus der Cloud liest es nie. |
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
| `Views/PaneState` | Ob ein Tab aktiv ist, in der geteilten Ansicht daneben liegt oder verborgen ist. |
| `Views/ContextMenu` | Legt fest, welche Befehle ein Rechtsklick auf Einträge, freie Fläche oder Seitenleiste anbietet. |
| `Views/FolderItemsView` | Die Einträge eines Ordners in allen drei Ansichten, mit Spaltenköpfen. |
| `Views/ViewOptionsView` | Auswahl von Ansicht, passenden Größen und Sortierung. |
| `Views/SidebarView` | Seitenleiste mit drei Abschnitten, die sich einklappen lassen. Zeigt den Schnellzugriff in der Form, die in den Einstellungen gewählt ist. |
| `Views/EntryDragging` | Zieht Dateien aus der Liste und entscheidet, wo in einem Eintrag das möglich ist. |
| `Views/DetailsColumns` | Breite der Spalten in der Detailansicht, und welche genug Platz haben. |
| `Views/SettingsView` | Seite mit den Einstellungen, nach Themen geordnet, und „Über Skerry“. Baut immer nur das gewählte Thema. Liegt an der Stelle des aktiven Tabs, der solange pausiert. |
| `Views/HubView` | Der Hub, die eigene Startseite. Liegt wie die Einstellungen an der Stelle des aktiven Tabs. |
| `Views/HubTiles` | Baut das Aussehen der einzelnen Kacheln und Widgets. |
| `Views/HubEditing` | Kacheln im Bearbeitungsmodus auswählen, einzeln oder gemeinsam verschieben und in der Größe ändern, mit Maus oder Tastatur. |
| `Views/HubRectangle` | Im Bearbeitungsmodus mehrere Kacheln mit einem Rahmen auswählen. |
| `Views/HubItemDialog` | Fragt nach Name und Adresse einer Kachel. |
| `Views/FolderLookDialog` | Auswahl von Farbe, Symbol oder Bild für einen Ordner. |
| `Views/PreviewDialog` | Große Vorschau mit der Leertaste. Pfeiltasten wechseln zum nächsten Eintrag. |
| `Views/BatchRenameDialog` | Fragt nach neuen Namen für mehrere Einträge und zeigt vorher das Ergebnis. |
| `Views/ShortcutOverview` | Liste aller Tastenkürzel in den Einstellungen. |
| `Views/AppearanceView` | Auswahl von Theme, Farbstil, eigenen Farben und Hell/Dunkel, Teil der Einstellungen. |
| `Views/QuickAccessView` | Form des Schnellzugriffs und die Listen zum Aufräumen und Importieren, Teil der Einstellungen. |
| `Views/WindowShadow` | Eigener Fensterschatten unter Windows 10, aus vier schmalen Fenstern. Nur `WindowFrame` benutzt ihn. |
| `Views/WindowFrame` | Ersetzt Titelleiste und Rahmen von Windows. Einzige Stelle der App mit Fenster-Handles. |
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
| `Controls/EntryGridLayout` | Ordnet die Einträge nach `EntryGrid` an. Ersetzt die Layouts von WinUI, die beim Verkleinern abstürzen konnten. |
| `Controls/HubLayout` | Ordnet die Kacheln des Hubs nach `HubGrid` an. |
| `Controls/SectionStack` | Ordnet die Abschnitte der Seitenleiste an und legt ihre Höhen in einem Durchgang fest. Grenzen, die ein Ereignis nachträglich ändert, ließen WinUI abstürzen. |
| `Controls/SectionResizing` | „Freistellen“ und „Fixieren“ der Höhe eines Abschnitts. |
| `Controls/SplitPanes` | Teilt den Inhalt in zwei Hälften mit verschiebbarer Grenze. |
| `Controls/Dialog` | Dialoge im Skerry-Design. `DialogQueue` zeigt sie nacheinander, weil WinUI bei zweien zugleich einen Fehler auslöst. `ShowForm` ergänzt die Eingabetaste und die Prüfung der Felder. |
| `Controls/PageClosing` | Schließen einer Seite (Einstellungen, Hub) per Knopf und Esc. |
| `Controls/StyledElements` | Texte und Symbole mit einem Stil aus `Themes`, wenn der Code sie erzeugt. |
| `Controls/ColorButton` | Knopf, der eine frei wählbare Farbe zeigt und ändert. |
| `Controls/RepeaterElements` | Findet den Eintrag zu einem Element oder einer Position in einem `ItemsRepeater` und scrollt zu einem Eintrag. |
| `Controls/CollapsibleSections` | Überschriften, die ihren Inhalt ein- und ausklappen, in Seitenleiste und Einstellungen. Merkt sich den Zustand. |
| `Controls/ValueSlider` | Schieberegler mit Name und Wert. Ein Doppelklick setzt ihn zurück. |
| `Controls/SizeSlider` | `ValueSlider` für eine der Größen aus `ViewOptions`. |
| `Controls/WheelSizing` | Strg und Mausrad ändern eine Größe aus `ViewOptions`. |
| `Controls/SettingsCard` | Karten, Hinweise, Auswahlfelder und Knöpfe der Einstellungsseite. |
| `Controls/SwitchButton` | Zeile mit Name und Schalter. |
| `Controls/ChoiceButton` | Auswahlfeld, das wie eine Kachel aussieht. |
| `Themes/ThemeResource` | Zugriff auf Größen und Stile aus `Themes`, wenn der Code sie braucht. |
| `Themes/ColorStyles` | Farbwerte aller Farbstile. Reine Daten: Ein neuer Stil ist nur ein neuer Eintrag, die Tests prüfen ihn automatisch. `CreatePalette` leitet aus vier selbst gewählten Farben alle übrigen ab. |
| `Themes/WindowThemes` | Die Themes: woraus die Flächen bestehen (deckend oder Glas). Reine Daten, mit jedem Farbstil kombinierbar. `ApplyTheme` rechnet beides zusammen, `TextBackgrounds` nennt alle Flächen, auf denen Text liegen kann. |
| `Themes/GlassMaterial` | Was Glas mit den Farben dahinter macht: Tönung, Helligkeitsgrenzen, Sättigung, Unschärfe. Reine Rechnung, damit die Tests den Kontrast auf Glas prüfen können. |
| `Themes/GlassEffect` | Dieselbe Rechnung als Effekt für die Grafikkarte, zusammen mit dem Weichzeichner. |
| `Themes/GlassBrush` | Pinsel für Flächen aus Glas, die zeigen, was im Fenster hinter ihnen liegt. |
| `Themes/WindowBackdrop` | Hintergrund des Fensters: durchsichtig, nötig für runde Ecken unter Windows 10, oder Glas mit dem Bildschirm dahinter. |
| `Themes/DesktopGlass` | Entscheidet, was hinter dem Glas des Fensters zu sehen ist, siehe [Glas](#glas). |
| `Themes/FolderChoices.h` | Farben und Symbole, die für Ordner zur Wahl stehen. |
| `Themes/DriveTemplates.xaml` | Aussehen eines Laufwerks, in Seitenleiste und Hub. |
| `Themes/ThemeService` | Einzige Stelle, die Farben und Theme umschaltet. Füllt die Pinsel aus `Colors.xaml` und merkt sich die Wahl in `UserSettings`. |
| `Themes/BackgroundImage` | Das Hintergrundbild, das der Benutzer gewählt hat. |
| `Themes/Colors.xaml` | Pinsel nach Bedeutung, ohne Farbwerte. Nur der Kontrastmodus ist hier festgelegt, er kommt von Windows. |
| `Themes/Metrics.xaml` | Größen, Abstände, Radien, Schriften. |
| `Themes/IconButton.xaml` | Aussehen aller Knöpfe, die nur ein Symbol zeigen (Fenster, Werkzeugleiste). |
| `Themes/Tile.xaml`, `Themes/Section.xaml`, `Themes/Sidebar.xaml`, `Themes/Choice.xaml`, `Themes/ColumnHeader.xaml`, `Themes/Dialog.xaml`, `Themes/Menu.xaml`, `Themes/Settings.xaml`, `Themes/Hub.xaml`, `Themes/Pane.xaml`, `Themes/SelectionFrame.xaml` | Aussehen und Zustände der Kacheln, der einklappbaren Überschriften, der Seitenleiste, der Auswahlfelder, der Spaltenköpfe, der Dialoge, der Menüs, der Einstellungen, des Hubs und der geteilten Ansicht. |
| `ProgramVersion.h` | Einzige Stelle für die Versionsnummer. |
| `Skerry.rc` | Programmsymbol und Versionsangaben der `.exe`. Quelle des Symbols ist `assets/icons/app/skerry.svg`, die `.ico` daneben ist daraus erzeugt (16 bis 256 Pixel). `docs/design/skerry-logo.svg` ist das Logo als einzelne Datei zum Weitergeben. |
| `Themes/IconProvider` | Einzige Stelle, die Icon-Dateien kennt. Ordnet auch Dateitypen ihre Icons zu. Neue Icons zusätzlich in `Skerry.App.vcxproj` eintragen. |

### Sprachen

Kein Text für den Benutzer steht direkt im Code oder XAML, alles kommt aus `CurrentTexts()`. Die Sprache gilt für den ganzen Prozess und steht nach dem Start fest. Das ist die einzige Ausnahme von der Regel „kein globaler Zustand“: Sonst müsste jede Klasse, die eine Fehlermeldung erzeugt, die Texte übergeben bekommen. Eine neue Wahl in den Einstellungen gilt deshalb ab dem nächsten Start.

Ohne Wahl richtet sich Skerry nach Windows, sonst gilt Englisch. Protokoll und Namen von Vorgängen (`Guard`) sind immer englisch.

Neue Sprache: eine Datei neben `German.cpp` anlegen, sie in `Texts.h`, `Language.cpp` und `Skerry.Core.vcxproj` eintragen und in `package.ps1` den Sprachordner von WinUI ergänzen.

### Wie das Fenster ohne Rahmen funktioniert

`WindowFrame` dehnt die Inhaltsfläche über das ganze Fenster aus (`WM_NCCALCSIZE`). Der Fensterstil bleibt unverändert, deshalb funktionieren Schatten, Andocken und Systemmenü weiter. Über `InputNonClientPointerSource` erfährt Windows, welche Flächen Titelleiste, Rand oder Maximieren-Knopf sind. Knöpfe und Eingabefelder in `WindowTitleBar.Center` und `WindowTitleBar.Tools` sind als `Passthrough` eingetragen und bleiben normal bedienbar. Alles dazwischen verschiebt das Fenster.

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

Das Ziehen übernimmt WinUI vollständig. Die Funktion von Windows (`DoDragDrop`) geht nicht: WinUI bekommt die Maus auf einem Weg, den sie nicht kennt, und das Fenster steht still, bis die Taste losgelassen wird. Nachteil: WinUI verrät anderen Programmen nicht, welche Maustaste gedrückt ist. Der Explorer hält das Ziehen dann für eines mit der rechten Taste und kann mit einem Menü nachfragen. Skerry erlaubt darum nur eine Aktion, wählbar in den Einstellungen (`OutsideDrop`), oder alle mit Menü. Mit gedrückter Strg- oder Umschalttaste fragt der Explorer trotzdem immer, das lässt sich von Skerry aus nicht ändern. WinUI fragt außerdem nur bei einer Mausbewegung nach der Aktion, daher wechselt der Text beim Drücken von Strg erst dann. Dateien, die in Skerry bleiben, erkennt `FileDrag` an einer eigenen Markierung. Für sie gilt die Einschränkung nicht.

Während `ItemsView` Einträge verliert, kann das Lesen seiner Auswahl fehlschlagen. `FolderItemsView::ChangeSelection` liest sie deshalb erst, wenn alle Änderungen fertig sind.

In Listen und Details zieht der Name die Datei, der freie Platz daneben den Auswahlrahmen. WinUI prüft `CanDrag` beim Drücken der Taste, `EntryDragging::Prepare` setzt es daher schon vorher, wenn die Maus über den Eintrag fährt.

Der Rahmen erfasst auch Einträge, die aus dem Bild gescrollt sind und kein Element mehr haben. `EntryGrid` berechnet ihre Lage.

### Hub

Der Hub ersetzt auf Wunsch die Startseite und einen leeren Desktop. Seine Kacheln stehen in `settings.json` (`hub`): Programme, Dateien, Ordner, Webseiten, Überschriften, Notizen, Uhr, Laufwerke und zuletzt verwendete Dateien. Webseiten öffnen im Standardbrowser. Ihr Symbol lädt Skerry einmal von der Webseite selbst und behält die Kopie, bis die Kachel geändert wird. Beim Anlegen schlägt es auch ihren Namen vor. Beides lässt sich abschalten.

Kacheln zeigen das echte Symbol eines Programms. Liegt eine Datei nur in der Cloud, erkennt `ThumbnailService` das an ihren Attributen und nimmt das Symbol des Dateityps.

### Suche

`FolderViewModel::Search` filtert die Namen im offenen Ordner. Ist es eingeschaltet, sucht `FolderSearch` im Hintergrund zusätzlich in den Unterordnern. Versteckte Ordner, Verknüpfungen auf Ordner und reine Cloud-Ordner werden ausgelassen, nach 2000 Treffern ist Schluss. Treffer aus Unterordnern werden nicht überwacht. Ein Ordnerwechsel leert die Suche, in Skerry angelegte oder eingefügte Dateien ebenfalls, damit sie sichtbar sind.

Tastenkürzel für Dateien (`Command::isForFiles`) gelten nicht, solange der Benutzer tippt oder ein Dialog offen ist. Sonst würde Entf in der Adressleiste Dateien löschen.

### Updates

Jeder Schritt braucht einen Klick: suchen, herunterladen, installieren. Eine laufende `.exe` lässt sich nicht ersetzen, deshalb installiert die neue Version sich selbst:

1. Skerry lädt das Zip nach `%LOCALAPPDATA%\Skerry\updates`, prüft es gegen die Prüfsumme von GitHub und entpackt es mit `tar.exe` von Windows.
2. Es startet die neue `app\Skerry.exe` von dort mit `--install-update` und beendet sich.
3. Die neue Version wartet darauf, verschiebt die alten Dateien in den Unterordner „Previous version“, kopiert sich an deren Stelle und legt den Unterordner in den Papierkorb. Geht etwas schief, kommen die alten Dateien zurück.
4. Sie startet Skerry am gewohnten Ort mit `--updated`. Dieses räumt den Download weg.

Ausgetauscht werden nur Einträge aus `app\package-contents.txt`, der Liste von `package.ps1`, also `Skerry.exe` und der Ordner `app`. Eigene Dateien daneben bleiben. Der Ordner `app` wird als Ganzes ersetzt. Ohne diese Liste, etwa bei selbst gebauten Versionen, bietet Skerry keine Installation an.

Für ein Release: Version in `ProgramVersion.h` erhöhen, `package.ps1` ausführen, auf GitHub ein Release mit dem Tag `v` + Version anlegen und das Zip unverändert anhängen, dazu die einzelne `.exe`. Die Updates benutzen nur das Zip.

### Glas

Windows zeichnet nur weich, was hinter einem Fenster liegt, solange die Transparenzeffekte eingeschaltet sind. `DesktopGlass` wählt deshalb selbst und wechselt sofort, wenn sich die Einstellung ändert:

- **An:** `WindowBackdrop` zeigt den echten Bildschirm hinter Skerry. Unter Windows 11 gibt es dafür eine offizielle Einstellung (`DWMWA_USE_HOSTBACKDROPBRUSH`), unter Windows 10 nur die nicht dokumentierte Funktion `SetWindowCompositionAttribute` (`WindowFrame::RequestDesktopPicture`).
- **Aus:** Skerry malt das weichgezeichnete Hintergrundbild des Desktops an die Stelle, an der es hinter dem Fenster läge. Andere Fenster sind dann nicht zu sehen. Hat das Bild nur eine Farbe, kommen weiche Lichter in den Farben des Farbstils dazu.

Beide Wege rechnen mit demselben `GlassMaterial`. Es drückt jede Farbe dahinter in einen festen Helligkeitsbereich, deshalb bleibt Text immer lesbar. Der Kontrastmodus von Windows schaltet das Glas ab.

### Klassisches Windows-Menü

`ShellContextMenu` läuft auf einem eigenen `ShellThread` mit unsichtbarem Fenster, weil der Thread beschäftigt ist, solange das Menü offen ist. Erweiterungen anderer Programme laufen dabei im Prozess von Skerry und können ihn abstürzen lassen. Kommt das vor, wandert das Menü in einen Hilfsprozess.

Die Shell liefert Farben ohne eingerechnete Deckkraft (gemessen unter Windows 10). `ThumbnailLoader` rechnet sie um, weil WinUI das erwartet.

## Skerry.Launcher (`src/Skerry.Launcher`)

Die kleine `Skerry.exe`, die im fertigen Programmordner neben `app` liegt. Sie startet `app\Skerry.exe` und beendet sich. Fehlt der Ordner, erklärt sie, dass das Zip vollständig entpackt werden muss. Sie übersetzt die wenigen nötigen Dateien aus Core selbst, weil sie ohne C++-Laufzeit auskommen muss. Beim Entwickeln wird sie nicht gebraucht, `run.ps1` startet Skerry direkt.

Dasselbe Programm ist auch die einzelne `.exe`: `package.ps1` legt den ganzen Programmordner komprimiert als Ressource hinein. Beim ersten Start packt sie ihn nach `%LOCALAPPDATA%\Skerry\program` aus, jede Version in einen eigenen Ordner, und startet ihn von dort. Als letzte Datei entsteht `unpacked.txt`. Fehlt sie, wurde das Auspacken unterbrochen und beginnt von vorn. Updates ersetzen den ausgepackten Ordner, die einzelne `.exe` selbst bleibt, wie sie ist, und startet danach die neue Version. Ordner älterer einzelner `.exe` räumt Skerry nicht weg.

## Tests (`tests/Skerry.Core.Tests`)

CppUnitTest aus Visual Studio, gebaut mit AddressSanitizer.

| Datei | Aufgabe |
|---|---|
| `TestFolder` | Frischer Ordner unter `%TEMP%\SkerryTest`, der sich selbst aufräumt. Einzige Stelle, die direkt löschen darf. |

## Bauen

| Datei | Aufgabe |
|---|---|
| `build.ps1`, `test.ps1`, `run.ps1` | Bauen, testen, starten. |
| `package.ps1` | Baut von Grund auf und legt den fertigen Programmordner samt Zip und einzelner `.exe` unter `build/Package` ab. Dazu gehören die Visual-C++-Laufzeit und alle Lizenztexte. Von den Sprachordnern von WinUI bleiben nur die der Sprachen von Skerry. |
| `scripts/SingleProgram.ps1` | Packt den Programmordner in die einzelne `.exe`. |
| `scripts/VisualStudio.ps1` | Findet Visual Studio und ruft MSBuild auf. |
| `Directory.Build.props` | Ausgabeordner, Pakete und Windows-SDK für alle Projekte. |
| `Cpp.Common.props` | Compiler- und Linkerregeln für alle Projekte. |

Alle Ausgaben liegen unter `build/`, NuGet-Pakete unter `packages/`. Die `packages.lock.json` halten die Paketversionen fest und gehören ins Repository.

Festlegung: COM-Zeiger sind in Core `wil::com_ptr`, da Core kein C++/WinRT benutzt, und in der App `winrt::com_ptr`.
