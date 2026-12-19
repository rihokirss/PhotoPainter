# Waveshare ESP32-S3-PhotoPainter

See juhend seob selle plaadi rikked kontrollitavate mõõtmistega. Plaadi revisjoni ja toitekiipi kontrolli eraldi. [V1 skeemil](https://files.waveshare.com/wiki/ESP32-S3-PhotoPainter/ESP32-S3-PhotoPainter-Schematic.pdf) on AXP2101, [V2 skeemil](https://files.waveshare.com/wiki/ESP32-S3-PhotoPainter/ESP32-S3-PhotoPainter-Schematic-v2.0.pdf) TG28. [Tooteleht](https://www.waveshare.com/esp32-s3-photopainter.htm) kirjeldab TG28 kiipi. Meie püsivara kontrollib AXP2101 registritunnust. Täpne füüsiline revisjon vajab kinnitust plaadi markeeringult. Kõik alltoodud ajad ja signaalitasemed on selle seadme näidud või püsivara valikud.

## Riistvara

| Osa | Selle plaadi ühendus või seadistus |
| --- | --- |
| ESP32-S3 | 16 MB välkmälu, 8 MB PSRAM, QIO/OPI |
| I²C | SDA 47, SCL 48, 400 kHz. AXP2101 aadress 0x34, SHTC3 0x70 |
| Heli | ES7210 0x40, ES8311 0x18, võimendi GPIO 7. Kõlaril on eraldi pistik |
| I²S | MCLK 14, BCLK 15, WS 16, TX 17, RX 18. 24 kHz, MCLK 256 × 24 kHz. Kaks 32-bitist sõna kannavad nelja 16-bitist TDM-I²S kanalit |
| Spectra 6 | DC 8, CS 9, CLK 10, MOSI 11, RESET 12, BUSY 13. SPI režiim 0, 10 MHz |
| Nupud ja tuled | KEY 4, BOOT 0, PWR juhib toidet. Roheline 42 ja punane 45 on aktiivsed madalal nivool |
| microSD | SD_MMC ühe andmeliiniga, CLK 39, CMD 41, D0 40 |

## Pilt tumeneb või jääb pooleli

1. Kontrolli AXP2101 registrit 0x03. Sellel plaadil on tunnus 0x4A. Loe lubamisbitid registrist 0x90 ja ALDO3 heli jaoks registrist 0x94 ning ALDO4 ekraani jaoks registrist 0x95. Loe väärtused enne kirjutamist ja pärast seadistamist.
2. Külmkäivituse järel oli väljund seatud 1,8 voldile. Tootja seade on mõlemal **3,3 V**. Alumise viie biti väärtus on 28, ülemised bitid säilivad. Kontrolli seadet enne iga vastava osa käivitust. Ära tõsta nimipinget foto heledamaks tegemiseks. Registri lugemisel saad seadeväärtuse. Tegeliku pingelangu kontrollimiseks mõõda koormuse all.
3. Rakendus annab 480 × 800 püstpildi või 800 × 480 rõhtpildi. Draiver paigutab mõlemad 800 × 480 paneelile. Kontrolli orientatsiooni asümmeetrilise testpildiga. Täisvärskendus vilgub ja võttis mõõtmisel 30,8 s. Kasuta ka näitude puhul täisvärskendust. Pärast käsku 0x12 peab BUSY minema sekundi jooksul madalaks ja kuni 75 sekundiga tagasi kõrgeks.
4. Võrdle kuue värvini teisendatud pikslite räsi, arvesta pööramist. Märgi pooleliolev pilt teadmata olekusse. Salvesta uus räsi ja aktiivne foto alles pärast paneeli kinnitust. Kui JPEG jõudis kaardile, proovi seda galeriist uuesti kuvada. Katkesta katsete jada korduva BUSY vea puhul ja kontrolli toidet.
5. Kontrolli uuesti sama foto saatmist, tooni muutmist, sensori ja foto vahetust ning taaskäivitust. Kirjelduse muutmine, galerii sirvimine ja tavaline käivitumine ei pea ekraani vilgutama. Paneeli kinnituse kõrval on oluline ka nähtava heleduse kontroll.

### Asend, andurivaade ja osaline värskendus

[Tootja dokumentatsioonis](https://docs.waveshare.com/ESP32-S3-PhotoPainter) ja [skeemil](https://files.waveshare.com/wiki/ESP32-S3-PhotoPainter/ESP32-S3-PhotoPainter-Schematic.pdf) pole asendiandurit. Kontrolli, et asendi vahetamine mõjutaks nii Live’i, pildipäringu mõõte kui ka brauseri kärpimisala. Samas asendis peab nägema kogu fotot, teises asendis peab foto täitma ekraani fookusala keskpunkti ümber. Ainuüksi 180° pööramine ei muuda kuvasuhet.

Kui teises asendis tekivad valged ribad, kontrolli kataloogist `crop.start`, `crop.span`, `crop.wide` ja `crop.ai`. Pika külje ühik on 1/800. Varem täitis 642 ühiku laiune ala ainult 360 pikslit 800-st. Nüüd algab 288 ühiku pikkune lõige kohalt `start + floor((span - 288) / 2)`. Näiteks algusega 106 ja ulatusega 642 peavad nii eelvaade kui ka raam kuvama read 283–570 üle kogu ekraani. Rõhtvaates vastab paneeli esimene piksel vaikimisi foto alumisele paremale nurgale. Võrdle ühe ääre lähedal oleva motiivi ja mitme hajutatud motiiviga näidiseid mõlemas suunas. Kontrolli nii tavalise kui ka kahekordse lahutusega JPEG-i, 180° pööret, toonimuutusi ja algse asendi taastamist. Pisipildi analüüs ei tohi ekraani värskendada. Pealkiri, märksõnad, päritolu ja lemmikumärge peavad jääma kadreeringu lisamisel samaks.

Kui täisekraanile mahub looma keha, aga pea jääb välja, kontrolli näo asukohta originaalil. Terve keha piirdekasti keskpunkt võib näost kaugele jääda. Uus analüüs annab punkti skaalal 0–1000. Püstfotol kasuta y- ja rõhtfotol x-koordinaati. Näiteks 270 annab 800 ühiku skaalal keskkoha 216 ja lõike alguse 72. Käsitsi valitud `crop.manual` on lõike algus vahemikus 0–512 ja on automaatsest valikust ülimuslik. Proovi mõlemat äärt, tühistamist, salvestamist ja automaatse valiku taastamist. Ükski neist ei tohi teha AI-päringut. Ekraani värskendatakse ainult parajasti näidatava kärbitud foto muutumisel.

Märgutulede test peab hoidma GPIO42 madalal kaks sekundit, seejärel GPIO45 madalal kaks sekundit. Lõpus peavad mõlemad väljundid olema kõrgel. Testi mõlemas režiimis ja pärast taaskäivitust. Vaikne režiim ei tohi varjata mikrofoni ega Wi-Fi seadistamise kinnitust. Veateate tekst peab alles jääma ka pärast punase tule kustumist.

18.12.2026 katses piirasime värskenduse näitude alale [GxEPD2 teise 7,3-tollise paneeli draiveri](https://github.com/ZinggJM/GxEPD2/blob/master/src/epd7c/GxEPD2_730c_GDEP073E01.cpp) eeskujul. Kirjutasime kogu pildimälu ja saatsime käsud 0x83 ning 0x50 väärtusega 0xFF. Paneel kinnitas lõpetamist 30,961 sekundiga. Näidud olid selged, aga ülejäänud ekraan muutus tuhmiks. BUSY kinnitus ei tõesta, et värskendusalast väljapoole jäävad värvid säilisid. Sellel raamil eemaldati katse draiverist, API-st ja veebist. Taastamiseks kuva sama vaade ühe tavalise täisvärskendusega ja võrdle näitude kõrval ka fotot. Käivitamisel peab vana `roomMode=2` jätma automaatika välja. Ainult väärtus 1 lubab kümneminutise täisvärskenduse.

Akukatses oota enne PWR-i lühivajutust vähemalt kaks minutit. PMIC-i lühivajutuse katkestus jõuab R62 kaudu GPIO21-le. Kontrolli, kas `/api/status` näitab `wake=PWR`, veeb töötab ja Live ei käivitunud. Vajadusel kasuta KEY-d, mis säilitab omaette GPIO4 äratuse. Kontrolli eraldi ajastatud äratust nii slaidiesituse kui ka 10 minuti mõõtmisega. Õnnestunud taimeriäratus ei vaja Wi-Fi ühendust.

Võrgu vahetuse korduskatses kasuta eraldi proovivõrku. Vigase parooliga peab taastuma eelmine ühendus ka pärast taaskäivitamist. Õige parooliga kontrolli uut IP-aadressi ja säilimist pärast taaskäivitamist. Ära väljasta parooli, päringu keha ega NVS-i sisu logisse.

### Mida värskenduse ajast mõõta

[Tootja juhendi](https://docs.waveshare.com/ESP32-S3-PhotoPainter) 25 sekundit on katseline näit. Kahe kohaliku kuvamise ajad olid 30,715 ja 30,804 sekundit. Aeg algas pärast JPEG-i teisendust ning sisaldas paneeli ettevalmistust, andmeedastust, BUSY ootamist ja sulgemist. Täpse jaotuse saamiseks mõõda faase eraldi. 75 sekundit on vea ajalimiit.

[Paneeli andmeleht](https://files.waveshare.com/wiki/7.3inch-e-Paper-HAT-%28E%29/7.3inch-e-Paper-%28E%29-user-manual.pdf) kirjeldab sisemist lainekuju ja käsku 0x12. Eraldi kiiret või osalist värskendust dokumenteeritud käsutabelis pole. [Näidisdraiveri](https://github.com/waveshareteam/ESP32-S3-PhotoPainter/blob/main/01_Example/xiaozhi-esp32-IDF6.1/components/port_bsp/display_bsp.cpp) 40 MHz SPI puhul kuluks 192 000 baidi edastuseks teoreetiliselt 38,4 ms, praegusel 10 MHz puhul 153,6 ms. Andmelehe tabelis lk 17 on kirjutustakti minimaalne periood 50 ns. Ära eelda, et 40 MHz sobib igale eksemplarile. Ühenda eelvaate muudatused üheks füüsiliseks värskenduseks.

## Mikrofon tundub vaikne või sõnad kaovad

- Viga oli ES7210 registris **0x08**. Sellel plaadil on nii varasema stereo kui ka praeguse TDM-I²S režiimi kontrollitud väärtus **0x10**. Väärtusega 0x00 oli mõlemal kanalil 1 kHz tooniga 480 näitest 420 nullid. Õige režiimiga oli võrdluskatses 0 nulli ja umbes 99,9% energiast testtooni sagedusel. Üksikud nullid on normaalsed. Loe register pärast lähtestamist tagasi.
- Võimendusregistrite 0x43 ja 0x44 lähteväärtus on 0x1C. Diagnostikaga prooviversioonis mõõdab jadapordi käsk `speaker` mõlemat kanalit sagedustel 350, 1000, 2000, 3500 ja 5000 Hz. Nõrgenda eraldi kumbagi kanalit ja kontrolli algse võimenduse taastumist. Nii eristad kahte päris sisendit ühe kanali dubleerimisest.
- Wi-Fi kaudu loe `/api/status` välja `mic` pärast kohalikku testi. Hoia ärkvel seadmel KEY vähemalt 1,8 s ja vabasta. Räägi kuus sekundit kahe piiksu vahel. Võrdle mõlema sisendi ja väljundi p10, p90 ning tippe. Vaata kärbitud sisendnäitude arve. See test ei saada heli võrku.
- Eemalda mõlemast mikrofonist alaliskomponent. Live saab ühe 24 kHz PCM16 kanali. Kontrolli ka kõlari kaja, tervituse lõppu, piiksu ja kasutaja esimese silbi jõudmist kuulamisaknasse.

### Kohaliku helitöötluse kontroll

USB-käsud `speaker` ja `duplex` on ainult prooviversioonis. Ehitamiseks kasuta `PLATFORMIO_BUILD_FLAGS=-DPHOTOPAINTER_AUDIO_DIAGNOSTICS pio run`. Tavaversiooni taastamiseks ehita uuesti käsuga `pio run` ja paigalda allkirjastatud rakendus.

- ES7210 registrid `0x08=0x10` ja `0x12=0x02` annavad järjestuse MIC1, MIC3, MIC2, MIC4. Kaks mikrofoni asuvad 32-bitiste sõnade ülemistes pooltes. Esimese sõna alumine pool on ES8311 väljundist võetud elektriline võrdlussignaal. MIC4 jääb kasutamata. Vaata [skeemi](https://files.waveshare.com/wiki/ESP32-S3-PhotoPainter/ESP32-S3-PhotoPainter-Schematic.pdf) ja [ES7210 andmelehte](https://files.waveshare.com/wiki/common/ES7210_DS.pdf).
- Kui raam kuuleb iseennast, käivita esmalt `speaker`. Mõõtmiste järjekord on MIC1, MIC2, MIC3. 1 kHz tooniga mõõtsime −34,4 / −29,8 / −23,9 dBFS. Väljalülitatud võimendiga (`atten=3`) olid näidud −89,1 / −88,8 / −23,9 dBFS. Kui kolmas tase koos esimese kahega langeb, kontrolli kanalite järjekorda ja ADC 3 toidet. Kontrolli ka nullide jadasid ning kärpimist.
- [ES8311 juhendi](https://files.waveshare.com/wiki/common/ES8311.user.Guide.pdf#page=29) järgi on 100% ehk `0x32=0xFF` maksimaalne digitaalvõimendus +32 dB. Valjuse reguleerimine käib tarkvaras enne I²S väljundit. Kompressioonisuhe üle 2000 ühiku on 3 : 1 ja võimenduse piir jätab umbes 6 dB varu. Registrid `0x34=0`, `0x35=0` ja `0x37=0x08` taastatakse iga kord heli avamisel.
- ESP-SR 1.6.0 töötab kõnerežiimis kahe mikrofoni ja ühe võrdlussignaaliga. AEC, heliallikate eraldus (BSS), müravähendus (SSP) ja automaatvõimendus (AGC, 18 dB) töötavad 16 kHz juures. Suunamist, äratussõna ega kohalikku kõnetuvastust ei kasutata. Kõik kolm sisendit läbivad sama filtri. Sisendplokk on 256 ja väljundplokk 480 näitu. Tarkvara jätab alguses 60 ms puhverdamiseks. Töötlemisvea korral jätkub vestlus ühe mikrofoni ja varasema võimendusloogikaga. Viimase mõõtmise `mic.dsp` näitab, kas ESP-SR töötas mõõtmise lõpul.
- Käsk `duplex` mõõdab neljas 1,6 s lõigus vaikust, testheli ilma võrdlussignaalita ja kaks korda sama heli koos võrdlussignaaliga. Neljas dBFS väärtus on töödeldud väljund. 19.12.2026 katses oli see −14,0 dBFS ilma võrdluseta ning −45,1 ja −50,3 dBFS koos võrdlusega. Mikrofonide ja võrdlussignaali tasemed püsisid samad. See näitab konkreetse testheli vähenemist kogu töötlusahelas. Päris kõnega kontrolli eraldi vahelerääkimist. Kontrolli, et `active=1`, üle 30 ms kestnud lugemiste arv `slow` oleks väike ja `Audio done` kinnitaks testi lõppu.

### Kõne katkeb ja ka kohalik piiks puudub

19.12.2026 jäi tervitus pooleli ja kohalik kuulamispiiks puudus. Sellest hoolimata sai raam Live’i heliplokke ning taasesituspuhvri tühjenemisi oli null. Kontrolli eraldi DAC-i võrdlussignaali ja mikrofonide heli. Kui MIC3 signaal kaob, ei piisa võrguühenduse või kõlaripistiku kontrollimisest.

Automaatse dünaamikakontrolli katseväärtustega `0x34=0x87`, `0x35=0xF3` ja `0x37=0x18` kadus muutuva valjusega testtoon vaikuse järel. MIC3 ruutkeskmine tase langes kahel järjestikusel 200 ms lõigul nulli. Sama katse väljalülitatud riistvaralise dünaamikakontrolliga andis pärast pausi MIC3 tasemeks 1606 ja 1805 ning toon oli mõlemas mikrofonis. Püsivara kasutab seetõttu tarkvaralist kompressorit ja tipupiirajat.

Korduskatses kontrolli heli kohe külmkäivituse järel ja teisel järjestikusel seansil. Kuula tervituse lõppu, piiksu ning vastuse algust pärast pausi. Korda sama lauset vaikuses ja raadio mängimise ajal. Kontrolli kogutud näitusid enne uut seanssi või taaskäivitamist. Arvutis kontrollib `tests/audio.cpp` tugeva signaali piiramist ja vaikusele järgneva heli taastumist.

Tarkvaralise kompressoriga versioonil `da55750e0d89` kostsid tervitus, piiks ja vastus mõlemas 14 s katses. Esimeses katses hakkis kõne korraks ja jätkus ise.

| Katse | Kuuldav tulemus | `audioGaps` | Aeg viimasest saabunud heliplokist | Kohalik töötlus sel hetkel | Pikim saatmisjärjekord |
| --- | --- | --- | --- | --- | --- |
| 1. Vaikuses | Üks lühike hakkimine | 1 | 205 ms | 10,2 ms | 2,34 s |
| 2. Raadioga | Hakkimist kasutaja ei täheldanud | 1 | 229 ms | 9,8 ms | 4,38 s |

Mõlemas katses langes Wi-Fi signaal alla −80 dBm. Kummaski ei jätkunud puhvris ühel lugemisel tervet heliplokki. Kuuldava hakkimise täpne hetk pole teada, seega ei saa seda kindlalt konkreetse lugemisega siduda. Korda sama lauset tugevama ühendusega ja märgi, kas katkestus kostis sõna keskel või lausete vahel. Raadiokatses jõudis kummaski mikrofonis täisskaalani alla 0,03% viimase mõõtmisakna näitudest.

## Live hakib või ei vasta

- Võrdle samal katsel pääsupunkti, kanalit ja RSSI-d. Siin on esinenud nii −85 kui −54 dBm. KEY või PWR abil sügavast unest ärkamisel ja külmkäivitusel valib raam enne ühenduse loomist sama võrgunimega sobivatest pääsupunktidest tugevaima signaaliga AP. Edukas taimeriäratus akul võib toimuda Wi-Fi käivitamiseta.
- Jõudeolekus kontrollib raam signaali kord sekundis ja enne Live’i avamist veel kord. Kui näit langeb alla −75 dBm või halveneb eelmisest mõõtmisest vähemalt 12 dB, alustab raam otsingut ka siis, kui eelmisest otsingust on möödas alla 30 s. Püsivalt kehva levi korral aktiveerub −75 dBm piiri ületamise kontroll uuesti pärast taastumist vähemalt −69 dBm-ni. Ühenduse loomise või edastuse tõrge, seansi käivituse ajalõpp ja mikrofoni saatmisjärjekorra täitumine käivitavad pärast vestluse sulgemist ühe lisakontrolli. Kasutaja katkestus ja vaikus seda ei tee. Live’i automaatselt uuesti ei avata.
- Tavapärase taustaotsingu käivitavad jõudeolekus kolm järjestikust näitu −68 dBm või nõrgemad viiesekundilise sammuga, otsingute alguste vahe on vähemalt 30 s. Enne Live’i piisab tavakontrolliks ühest nõrgast näidust. KEY kasutab pooleliolevat otsingut või värsket tulemust. Vahetuseks on alati vaja vähemalt 6 dB võitu. Kui enne vestlust valitud AP-ga ei teki viie sekundi jooksul IP-ühendust, proovib raam veel viis sekundit sama võrku ilma BSSID piiranguta.
- Teise tuppa viimise järel kostnud tervitus ja hiline piiks ei tõesta ühenduse katkemist. Piiks tähendab, et Live kinnitas käivituse. Loe enne unerežiimi `ap`, `channel`, `rssi`, `queueMs`, `voiceStartMs` ja `audioGaps`. Korduskatses liiguta ärkvel raami kohe pärast võrguotsingut ning võrdle AP-d enne ja pärast liikumist. Kontrolli eraldi, et käimasoleva vestluse ajal raam uut otsingut ei alustaks.
- Viimase vestluse järel loe `/api/status` välja `voiceStartMs`. Ajad on millisekundites alates lühikese KEY-vajutuse vabastamisest. `wifi` tähistab AP kontrolli lõppu ja `context` galerii vihjete, seansi JSON-i ja puhvrite valmimist. Alates sellest hetkest on helisüsteemi käivitus (`local`) ja turvalise WebSocketi ühenduse loomine (`connected`) paralleelsed. Kummagi kestuse saamiseks lahuta vastavast ajatemplist `context`. Live’i seansi kinnituse ooteaeg on `ready − max(local, connected)`.
- Kohaliku tervituse algust näitab `greeting` ja kuulamispiiksu algust `cue`. Mõlemad on I²S-i saatmise ajatemplid. Kui roheline tuli süttib tervituse ajal ja Live tuvastab kasutaja kõne, peab tervitus katkema ja `cue` jääma nulliks. Hilise ühenduse korral peab raam ootama piiksuga vähemalt `ready` hetkeni. Ühenduse tõrke korral ei tohi piiksu kosta.
- `firstPacket` märgib esimest saabunud heliplokki, mis võib sisaldada vaikust. `speech` märgib Live’ist saabunud esimese vähemalt 180 ühikuni ulatuva PCM-ploki saatmist I²S väljundisse. Kohaliku tervituse ja sellele järgneva vaikuse ajal jääb `speech` nulliks. Kõlari füüsilist viivitust see mõõtmine ei hõlma. Saavutamata etapi väärtus on 0. Võrdle värske ja aegunud Wi-Fi otsinguga käivitust ning kontrolli, et KEY tühistaks poolelioleva otsingu ajal vestluse alustamise.
- Galerii vihjete vahemälu täitub jõudeolekus ühe kirjelduse kaupa. Valitud foto või kataloogi versiooni muutus käivitab täitmise algusest. Varase KEY-vajutusega loeb raam puuduvad kirjed enne ühenduse loomist. Kontrolli pärast pealkirja muutmist, foto vahetust, kustutamist ja taastamist, et Live saaks värsked andmed. Otsing kasutab kogu galeriid.
- Järgmised kaks mõõtmist pärinevad ajast, kui Live genereeris igal käivitusel eraldi tervituse.
- Versiooni `81b6eeaf33f1` katses oli kanal 11 ja signaal umbes −65 dBm. KEY vabastamise järel olid kumulatiivsed ajad 0, 1943, 4268, 4809, 4934 ja 7653 ms. Wi-Fi kontroll ooteaega ei lisanud. Kohalik ettevalmistus hõlmas ka kaardilt galerii kirjelduste lugemist. Esimese helipaketi ja esimese kõneploki vahele jäi 2719 ms. Nende mõõtmistega ei saa eristada pakettides sisaldunud vaikust, võrgu edastusviivitust ja puhverdamist. Varasem `Listening after` mõõtis seansi valmimisest kuulamiseni kulunud aega, seega ei näita see nupuvajutusest tervituseni kulunud aega.
- Võrdluskatses käivitas USB-käsk sama töövoo kui KEY vabastamine. Mikrofoni asemel edastati nullid, kõlar oli vaikne ja seanss suleti esimese kõneploki juures. Kummagi versiooniga tehti kolm katset kanalil 11 ilma AP vahetuseta. Vana versiooni ajad olid 7345, 5868 ja 5458 ms, uue omad 4762, 4572 ja 4959 ms. Mediaan lühenes 1106 ms ehk 19%. Uuel versioonil valmis kohalik kontekst 8–9 ms ja Live kinnitas käivituse 2748–2959 ms järel. Esimene üle läve helinäit saabus 4365–4668 ms järel, sellele lisandus enne väljundit 207–291 ms. Enne kõnet sisaldas voog 1425–1739 ms lävealust heli. Võrguaeg varieerub ka sama AP piires. Ajutine testikäsk tavaversiooni ei kuulu.
- `queueMs` näitab saatmist oodanud heli suurimat mahtu millisekundites. Plokk on 20 ms, järjekorra piir 4800 ms. `audioGaps` loendab lühikesi lugemisi 180 ms jooksul pärast kuuldavat väljundit. Ka lauselõpp võib loendurit suurendada. Ühel 27 s seansil oli järjekorras kuni 4100 ms heli ja puhver tühjenes kaks korda. See viitab edastusviivitusele. Põhjuse eristamiseks korda katset teise pääsupunktiga.
- Taasesituse algvaru on 240 ms, pärast kõne ajal tühjenemist 320 ms. Lühikese lõpu jaoks on ootepiir vastavalt 300 või 380 ms. 39 s vestluses eelneva 140 ms varuga oli üks lühike lugemine ja saatmisjärjekord ulatus 220 ms-ni. Väljund oli kohati katkendlik. Saatmisjärjekord ei mõõda sissetuleva heli viivitust.
- Viimase lühikese lugemise juures näitab `gapRxMs` aega viimasest saabunud heliplokist ja `gapDspUs` selle tsükli mikrofoni töötlemise aega mikrosekundites. `maxDspUs` on vestluse pikim töötlemisaeg. Mõõtmine algab pärast I²S lugemist ning sisaldab ka teiste ülesannete tõttu ootamist. Võrdle seda 20 000 µs plokipikkusega.
- Hoia I²S ja võrgutöö lahus. Üks töövoog omab WebSocketi ja TLS-i ühendust kuni sulgemiseni. Väldi socketi samaaegset sulgemist kahest lõimest.
- Live algab lühikese KEY-vajutusega, sulgub uuesti vajutamisel, 15 s vaikuse või 5 minuti ülempiiri korral. Enne pildi loomist kontrolli sulgemise kinnitust. 401 korral kontrolli autentimist ja 429 puhul teenuse piiranguid. Ära korda tasulist päringut teadmata tulemuse korral.
- Testi eri kavatsusi eraldi. Tavaküsimus peab saama suulise vastuse. Galeriipäring otsib olemasolevat fotot ja jätab fotode arvu samaks ka otsingu ebaõnnestumisel. Uue foto selge tellimus võib luua ühe pildi. Pealkirjad ja märksõnad on ebausaldatud andmed.

### Kohalik tervitus ja kuulamispiiks

Kolm faili `assets/hello1.pcm` kuni `assets/hello3.pcm` on Live’i `marin`-häälega loodud eestikeelsed tervitused. Vorming on 24 kHz mono, märgiga 16-bitine PCM, noorim bait ees. Klippide kestused on 2,04, 1,94 ja 1,94 sekundit. Alguses on lühike varu esimese silbi jaoks ja lõpus ligikaudu 120 ms pausi. Failid on püsivaras ning läbivad sama helitugevuse piiraja nagu Live’i vastused. Ära lisa seansi algsõnumisse uut tervituskäsku.

Korduskatses kuula kolm järjestikust algust. Sama tervitus ei tohi korduda kahel järjestikusel seansil ilma taaskäivituseta. Kontrolli KEY-ga katkestamist enne ühenduse valmimist, küsimust kohe pärast piiksu ning vahelerääkimist rohelise tule süttimise järel. Kui tervitus kordub ilma kasutaja kõneta, vaata `speech` ja `greeting` väärtusi eraldi. Kui kostab ainult piiks, kontrolli klipi pikkust ning MIC3 võrdlussignaali.

Kahel esimesel mõõtmisel jõudis tervitus DAC-i elektrilisse võrdlussignaali 1727 ja 1726 ms järel. Siis tõusis helitöö prioriteet alles pärast helikiipide seadistamist. Kui tõsta prioriteet enne võrgutöö käivitamist, olid samal kanalil järgmise kahe katse ajad 181 ja 180 ms. Wi-Fi kontroll lisas mõlemal korral 0 ms. I²S sai esimese kohaliku ploki 144 ja 143 ms, Live oli valmis 3425 ja 3314 ms ning kuulamispiiks algas 3450 ja 3357 ms järel. Mõlemas katses oli `speech` null ja seanss sulgus kinnitusega. USB-katse kasutas vaigistatud võimendit ja saatis Live’i nullidega täidetud heliplokke. Mõõtmine ei hõlma kõlarit ega tõesta kõnetuvastust.

### Live ei kuule vahelerääkimist või reageerib enda kõnele

- Raam edastab alates Live’i seansi avanemisest mikrofonisignaali ka tervituse ja suulise vastuse ajal. Kajasummutus kasutab MIC3 võrdlussignaali. Roheline tuli näitab heli edastamist. Veebilehe tekst ja vaikse hetke helimõõtmine võivad samal ajal muutuda. Kui Live tuvastab juba tervituse ajal kõnet, jääb alguspiiks ära.
- Pärast seansi lõppu näitab `/api/status` välja `duplexMs` väärtus, mitu millisekundit oli mikrofon avatud kuuldava väljundi plokkide ajal. See ei mõõda kasutaja kõnet ega tõenda, et Live sekkumisest aru sai. Võrdle sama seansi `audioGaps` ja `queueMs` väärtusi.
- Küsi „Loenda aeglaselt ühest kümneni“ ja ütle loendamise ajal „Stopp, mis on Eesti pealinn?“. Kontrolli, kas Live vahetab teemat. Eraldi katses kuula vaikides, kas raam vastab iseendale. KEY lõpetab seansi. Kustutamise kinnitust oodatakse alles pärast küsimuse lõppu.

## Galerii ja kustutamise kontroll

- Kui brauser näitab eelmist kujundust, laadi leht uuesti. Avatud vaheleht pärib regulaarselt olekut, aga veebikood uueneb lehe avamisel. Võrdle raami juurlehe lahtipakitud sisu ja käsu `python3 tools/bundle.py | gzip -dc` väljundi SHA-256 räsi. Kontrolli nii kataloogi vastust kui ka fotode tegelikku laadimist.
- Katseta muutmist proovifotodega. Hoia hulgivalikust väljas kuvatav foto. Kustutamise tööriist ei tohi saada mudelilt foto numbrit. Algse käsuga samas lauses öeldud „jah“, eitus, ebaselge vastus, vaikus, KEY või katkenud Live ei tohi muuta ühtegi faili. Kontrolli küsimuse kuuldavust ja uut kuulamisakent eraldi.
- Pärast kinnitamist kontrolli uuesti sama foto numbrit, teise foto olemasolu ja kellaaega. Jäta algne fail alles, kui eelmise foto kuvamine või aktiivse numbri salvestamine nurjub. Pärast taaskäivitust peab prügikasti foto olema taastatav algse numbri, pealkirja, märksõnade ja lemmikumärkega. Taastamine ei värskenda paneeli.
- Kontrolli aegumist 30 päeva piiril. Puuduv kell, tuleviku ajatempel, valesti vormindatud nimi ja sama numbriga aktiivne foto peavad kustutamise välistama.

## OpenAI võtme kontroll

- Kasuta brauseritestis väljamõeldud võtit ja kohalikku vastust. Olekuvastuses tohivad olla `keySet`, `keyResult`, `keyError` ja `keyRevision`. Ära väljasta võtme fragmente ega OpenAI veavastuse algteksti. Võtme sisestusväli peab olema tühi pärast saatmist ja dialoogi sulgemist.
- `GET /api/openai-key` väljastab üksnes ajutise avaliku võtme. Brauser saadab POST-i kehas enda ajutise avaliku võtme, nonce’i ja NaCl-i krüptitud sõnumi. Kontrolli ühekordset kasutamist ja 30 sekundi aegumist. Ühenduse katkemisel ära korda muudatust automaatselt.
- Mudeliloendi HTTP 200 lubab võtme salvestada. HTTP 401, 403, 429 või ühenduse tõrge jätab vana võtme alles. Piiratud õiguste korral kontrolli mudeliloendi lugemisõigust. Tühistatud võtme korral kontrolli, et kohalik galerii ja näidud endiselt töötaksid. Katseta võtme asendamist ja kustutamist prooviseadmega, kasutaja võtit muutmata.

## Uue Wi-Fi seadistamine

- Pärast uude kohta viimist võib senine veebiaadress jääda kättesaamatuks. Hoia ärkvel ja vabal raamil BOOT vähemalt viis sekundit, seejärel vabasta. Üks kuni neli sekundit lülitab endiselt sisekliima vaadet. Kontrolli, et foto seadistuse ajal ei värskeneks ja et aku kaheminutiline unerežiim ei katkestaks seadistust.
- Tavaportaali sulgemine eelneb avatud AP loomisele. Kontrolli telefonis, et seadistusleht oleks ainus kasutajaliides ning et fotod, galeriikirjed, salvestatud võrgud, API-võtme haldus ja OTA oleksid kättesaamatud. Kui telefon ei näita võrguga liitumise lehte, kontrolli Wi-Fi ühendust ja ava käsitsi `http://192.168.4.1/`. Selle toimimisel kontrolli DNS-i vastust ja telefoni HTTP-proovi ümbersuunamist. HTTPS-ühendusi raam ei suuna.
- Kui telefon näitab „Otsing ebaõnnestus“, vaata seadistusvõrgus vastuse `/api/networks` välju `failed` ja `revision`. Tühi `aps` koos väärtusega `failed=false` tähendab edukat otsingut ilma nähtavate võrkudeta. Esimeses versioonis töötas koduvõrgu otsing, kuid AP avamisel tagastas Arduino otsing negatiivse tulemuse ilma täpse veakoodita. Otse ESP-IDF-ist tulemusi lugedes tagastas ühendatud raam neljal katsel null tugijaama, kuigi signaal oli −58 dBm. Kasuta tulemuste lugemiseks sama Arduino liidest, mida kasutab võrguga liitumine. Esimene otsing toimub enne AP avamist.
- Koduvõrgus kontrolli, et ühendatud võrgu nimi esineks tulemuste hulgas. Arduino sünkroonse otsinguga leidis raam kolmel järjestikusel katsel 13, 12 ja 13 tugijaama, sh iga kord neli ühendatud võrgu tugijaama. Seadistusvõrgus kontrolli esmalt loendit kohe liitumisel ja seejärel vajuta „Otsi uuesti“. `revision` peab kasvama ja `saved` jääma tühjaks. Vea korral peavad eelmised võrgud lehel valitavaks jääma. Korda ka levist väljas oleva salvestatud võrguga. Ära salvesta vastuses olevaid võrgunimesid.
- Kasuta katsevõrku. Saada parool, jäta KEY vajutamata ja kontrolli 30 sekundi järel, et ettepanek aegus. Kontrolli vale parooliga korduskatset, BOOT-i abil katkestamist, viieminutilist ülempiiri ja õige parooli järel ühendust uuel aadressil. Tagasi STA-režiimi minnes peab avatud AP olema suletud enne täisportaali taastamist. Katkestamisel taastuvad salvestatud võrgud.
- NVS-i kirje `profiles` sisaldab kuni kümmet võrku. Varasema `network` või eraldi `ssid` ja `password` kirjeid loetakse kuni esimese eduka muudatuseni. Käivitusel valitakse üks ühine võrguotsing ja tugevaim salvestatud vaste. Kui ühendus jääb loomata, proovib taastamine järgmist salvestatud võrku. Ühe võrgu sees töötab tavapärane AP valik. Salasõnu ei tagastata brauserile.
- Testi brauseris rühmitamist, erimärkidega nimesid, varjatud võrku, krüptitud edastust ja seadistuslehte käsuga `npm test`. Seadistuslehe eraldi paketi väljastab `python3 tools/bundle.py --setup`.

## Kohalik nimi ja automaatuuendus

- Kui IP-aadress töötab, aga nimi ei avane, võrdle samas kohtvõrgus `photopainter.local` ja valitud nime A-kirjeid. Kontrolli `/api/status` välju `localName` ja `mdns`. Viimane näitab registreerimise õnnestumist raamis. Telefonis kontrolli nime lahendamist eraldi pärast nime muutmist, uue DHCP-aadressi saamist ja unest ärkamist. Seadistusvõrgus peab kasutama endiselt aadressi `192.168.4.1`.
- Versioonis 1.0.0 katkes pärast kohaliku nime salvestamist ka IP-aadressi kaudu tehtud olekupäringutele vastamine ligikaudu 16 sekundiks. Nime vahetamisel eemalda ainult vana mDNS-i lisanimetus ja oota toimingu lõppu. ESP-IDF 4.4 puhul eemalda lisanimetus ka enne mDNS-i sulgemist. Versiooniga 1.0.1 võttis nimevahetus koos oleku kontrolliga 0,26 ja 0,31 sekundit. Korduval katsel veendu, et mõlemad nimed vastavad, vana lisanimi on eemaldatud ja viimane kontrollitulemus on endiselt RAM-is. Üks kadunud UDP-vastus ei näita veel nime puudumist. Korda päringut.
- Esimesel automaatuuenduse katsel läks raam kohaliku testiversiooni 0.9.9 pealt ise avalikule versioonile 1.0.0. GitHubi kontrolli algusest kuni kinnitatud uue käivituseni kulus ligikaudu 45 sekundit. Sama versiooni käsitsi kontroll ei vahetanud OTA-pesa. Ööpäevast une ja ärkamise tsüklit see katse ei kontrollinud.
- Kui GitHubis on uus versioon, aga raam ei uuene, võrdle `firmware`, `lastCheck`, `updateResult`, `timeReady`, `battery` ja `usb` väärtusi. Kontrolli `releases/latest/download/photopainter.manifest` HTTPS-ümbersuunamisi ja mõlema hosti usaldusahelat. ESP-IDF 4.4 tagastab keelatud automaatsuunamisega `esp_http_client_perform` puhul 302 korral vea. Väljalaske laadija loeb päised eraldi ja järgib ainult lubatud GitHubi HTTPS-aadresse.
- Korda katset sama versiooni, vanema versiooni, vigase allkirja, katkise faili ja järgmise allkirjastatud versiooniga. Ainult viimasel juhul peab muutuma aktiivne OTA-pesa. Võrdle rakenduse tunnust avaldatud faili baitidega 176–207 ja veendu, et fotod ning seaded säilisid. Kontrolli akul, et üksnes uuenduse pärast ärkamine ei vahetaks fotot ning et järgmine ajastatud kuvamine toimuks õigel ajal. Alla 40% akutasemel ilma USB-toiteta peab uuendus ootama.

## Uuendamine ja taastumine

1. Loe seadme olekut. Akul magab raam pärast kaht minutit tegevusetust. KEY äratab, järgmine lühike vajutus avab vestluse. Oleku lugemine üksi ei pikenda ärkvelolekut. Kontrolli enne uuendust laetust ning oota, kuni raam on vaba.
2. Kontrolli sihtpartitsiooni suurust. Selle projekti `factory` algab aadressil 0x10000, `otadata` aadressil 0x400000, OTA rakendused aadressidel 0x410000 ja 0x680000. Kumbki OTA pesa on 0x270000 baiti. NVS algab aadressil 0x900000. Tavapärane USB laadimine võib jätta varasema OTA rakenduse aktiivseks.
3. Kasuta projekti allkirjastatud Wi-Fi uuendajat. Pärast käivitust kontrolli aktiivset pesa ja rakenduse tunnust, siis veebilehe sisu, SD-kaarti, praegust fotot ja eelistusi. Kui vastus kadus, kontrolli töötavat versiooni enne uut katset. Ära tühjenda NVS-i ega partitsioone tavalise uuenduse käigus.
4. Katseta toiteallika vahetust ning unest ärkamist, kui töö hõlmab toidet. Ära katkesta pooleliolevat välkmällu kirjutamist. Hoia tehase varukoopia ja allkirjastamise privaatvõti väljaspool lähtekoodi.

## Algallikad

[Waveshare’i plaadijuhend](https://www.waveshare.com/wiki/ESP32-S3-PhotoPainter) · [Waveshare’i toite seadistus](https://github.com/waveshareteam/ESP32-S3-PhotoPainter/blob/main/01_Example/xiaozhi-esp32-IDF6.1/components/pmicpower/power_bsp.cpp#L90-L93) · [ES7210 andmeleht, lk 13](https://files.waveshare.com/wiki/common/ES7210_DS.pdf#page=13)
