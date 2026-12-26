# PhotoPainter

Püstine 480 × 800 või rõhtne 800 × 480 fotoraam Waveshare ESP32-S3-PhotoPainteri jaoks. Raam ühendub ise Wi-Fi ja OpenAI-ga. Pärast seadistamist piisab USB-C seinatoitest või ühendatud akust. Toiteta jääb viimane pilt nähtavale, kuid nupud ja Wi-Fi ei tööta.

## Kasutamine

- Vajuta korraks **KEY**. Raam mängib ühenduse loomise ajal ühe kolmest eestikeelsest tervitusest. Sama tervitus ei kordu kaks korda järjest ühe käivituse jooksul. Räägi pärast piiksu või rohelise tule süttimist. Kui Live tuvastab kõne juba tervituse ajal, katkeb tervitus ja piiks jääb ära. Vastusele saad vahele rääkida. Ütle näiteks „Tee foto lumisel oksal istuvast leevikesest“. Uus vajutus lõpetab vestluse. Juba alanud pilditellimust see ei tühista.
- Vajuta ärkvel ja vabal raamil **KEY kaks korda kiiresti**, et kontrollida GitHubi uuendusi. See teeb sama mis **Raami seaded → Seade → Püsivara → Kontrolli kohe**. Uuema allkirjastatud versiooni korral raam uuendab ennast ja taaskäivitub. Topeltvajutus ei ava Live’i. Ühe vajutuse järel ootab raam teist vajutust 320 ms. Magav raam ärata esmalt PWR-i või KEY-ga ja oota Wi-Fi ühendust.
- Kohaliku **mikrofonitesti** jaoks hoia ärkvel raamil KEY vähemalt kaks sekundit all ja vabasta. Räägi tavahäälega kahe piiksu vahel umbes kuus sekundit. Veebis näed jaotises **Raami seaded → Seade** mõlema mikrofoni ja töödeldud heli taset dBFS-ides ning viimati kasutatud helitöötlust. Nullile lähem väärtus tähendab valjemat heli. Test ei käivita Live’i ega salvesta kõnet. Kahe kanali ja väljundi koondnäidud on pärast testi või kuulamisvooru saadaval aadressil `/api/status` väljal `mic`. `p10` ja `p90` on 20 ms helilõikude ruutkeskmiste tasemete 10. ja 90. protsentiil. `clip` loendab täisskaalani jõudnud sisendnäite.
- **Raami seaded → Seade → Märgutuled** näitab laadimisolekut. Seal saab valida vaikse režiimi ja [vaadata kahe tagumise tule tähendusi](#märgutuled).
- Tervitused on püsivaras OpenAI Live’i `marin`-häälega salvestatud heliklipid. Nende mängimine ei vaja eraldi API-päringut. Piiks kostab siis, kui tervitus on lõppenud ja Live on valmis. Vastused ja pildisoovi kinnituse loob Live vestluse käigus. Kui ühendus katkeb, näeb veateadet veebilehel. Kõlar vajab eraldi ühendust trükkplaadiga.
- **Raami seaded → Ekraan** avaneb eelvaate alt või päise liugurite nupust. Püst- või rõhtasend salvestub kohe. AI loob nii hääl- kui ka tekstisoovi järgi vastavalt 960 × 1600 või 1600 × 960 JPEG-foto. Üleslaadimise kärpimisala järgib sama kuvasuhet. Teise asendi jaoks valib raam automaatselt kadreeringu. Seadete pisipildid näitavad mõlema asendi lõiget. Foto täidab ekraani servast servani. Kärbe jääb fookuspunkti ümber, nii et osa põhiobjektist võib kaadrist välja jääda. Algne foto jääb alles. Kui raam on tagurpidi, kasuta eraldi 180° pööramist.
- **Raami seaded → Ekraan → Pildi vahetus** on algul väljas. Vali 3 minutit kuni 24 tundi. Aeg algab valmis foto kuvamisest, värskendus lisab umbes 30 sekundit. Raam käib galerii järjest läbi ja alustab otsast. **Ainult lemmikud** näitab automaatselt vaid südamega fotosid. Galerii filter ja BOOT-i käsitsi sirvimine jäävad sellest sõltumatuks.
- **Päeva pilt** valib iga päev kell 8 Eesti aja järgi lemmikute seast ühe foto. Muutumatu valikuga jõuavad kordamööda raamile kõik lemmikud, enne kui algab uus juhuslik ring. Järjekord säilib ka unerežiimis. **24 tundi** loeb endiselt aega viimase kuvamise lõpust. Kui teist sobivat fotot pole või raamil on sisekliima, ootab pildivahetus. Üksiku lemmiku saab kuvada, kui ees on muu foto.
- **Säästurežiim** peatab alla 10% akutaseme korral automaatse pildivahetuse, päeva pildi ja sisekliima ekraani värskendamise. Raam ei ärka nende pärast. Käsitsi saab endiselt pilti vahetada ja näite kuvada. USB-toitel või alates 10% laetusest jätkub salvestatud ajakava. Intervall algab uuesti ja vahele jäänud pilte tagantjärele ei kuvata. Püsivara uuendamiseks on akutoitel endiselt vaja vähemalt 40%.
- **Öörahu 23–07** peatab automaatse foto- ja näitude vahetuse ööseks. Valik ilmub, kui valid intervalli või lülitad sisse näitude uuenduse. Käsitsi saab fotot alati vahetada. Öörahu ja päeva pilt ootavad kehtivat kellaaega. Akul ärkab raam taimeriga ning uinub pärast õnnestunud värskendust uuesti.
- **Üllata mind** näitab kohe teist juhuslikku fotot kogu galeriist. Nupu leiad pildivahetuse alt. Sama saab küsida häälega. Ütle **„Jäta see meelde“**, **„Lisa lemmikusse“** või **„Lisa lemmikutesse“**, et märkida raamil olev foto lemmikuks. Kordamine jätab südame alles. Veebinupp ja taimerid töötavad kohapeal, häälkäsk kasutab Live’i. Need toimingud ei telli uusi pilte.
- **Sisekliima → Kuva näidud** kasutab viimati näidatud fotot püstises asendis ülal ja rõhtasendis vasakul. Kui foto ja raami asend ühtivad, kasutab riba sama fookust nagu foto teise asendi lõige. Vali eelvaate alt **Pildiriba fookus**, puuduta originaalil olulist kohta ja salvesta. Fookus muutub mõlemas vaates. Ekraani värskendamisel säilivad näidud ja mõõtmisaeg. Teistpidi foto mahub ribale kogu pika külje ulatuses. Valik **10 min · kogu ekraan** värskendab kogu paneeli koos fotoga ja ekraan vilgub umbes 30 sekundit. Vaikimisi on mõlemad taimerid väljas. Automaatne näitude uuendus töötab ainult sisekliima vaates.
- **Raami seaded → Seade → OpenAI API-võti** võimaldab lisada, kontrollida, asendada ja eemaldada võtit. Lisa uus võti otse raami veebilehel. **Kontrolli ja salvesta** küsib OpenAI-lt [mudelite loendit](https://developers.openai.com/api/reference/resources/models/methods/list/). Võtmel peab olema loendi lugemisõigus. Ebaõnnestunud kontroll jätab senise võtme alles. **Kontrolli** proovib salvestatud võtit ilma Live’i või pildiloometa. Kontroll ei kinnita iga mudeli kasutusõigust ega kontojääki. **Eemalda** kustutab võtme raamist. Konto võtme tühistamiseks kasuta OpenAI kontot. Ilma võtmeta töötavad kohalik galerii, üleslaadimine ja sisekliima edasi.
- **Raami seaded → Wi-Fi** otsib nähtavaid 2,4 GHz võrke. Vali nimi ja sisesta parool. Sama nimega tugijaamad on koos. Ava nime all tugijaamade loend, et võrrelda kanaleid, signaali ja aadressi lõppu. Nupp **Otsi uuesti** värskendab loendit. **Peidetud võrk** lubab sisestada nime käsitsi.
- **Salvestatud võrgud** mahutab kuni kümme võrku. Seal saab muuta parooli või võrgu unustada. Praeguse võrgu unustamine jätab ühenduse alles kuni lahtiühendamiseni. Täis loendist eemalda enne uue võrgu lisamist üks kirje. Uus parool salvestub pärast IP-aadressi saamist. Ebaõnnestumisel säilivad vanad andmed. Tavavaates saab nähtava salvestatud võrguga ka otse ühenduda.
- **BOOT** näitab järgmist fotot, topeltvajutus eelmist. Hoia BOOT üks kuni neli sekundit all ja lase lahti, et näha toatemperatuuri ja suhtelist õhuniiskust. Sama toiming taastab foto. Näidud fikseeritakse koos mõõtmisajaga ja jäävad ka pärast taaskäivitust nähtavale. Pildiraami veebilehel uuenevad näidud automaatselt. Käivitamisel jäta BOOT vabaks. **PWR** juhib toidet.
- **Raami seaded → Seade → Raami aadress** muudab kohalikku nime. Vaikimisi on see [raam.local](http://raam.local/). Vali koduvõrgus vaba nimi, kuni 32 märki tähtedest a–z, numbritest ja sõnadevahelistest sidekriipsudest. Pärast salvestamist ava uus aadress. [photopainter.local](http://photopainter.local/) jääb varuaadressiks.
- Ava raami IP-aadress sama koduvõrgu brauseris. Kui võrk toetab mDNS-i, sobib ka [photopainter.local](http://photopainter.local/). IP-aadressi näeb ruuteri ühendatud seadmete loendis või USB-jadapordi käsuga `status` kiirusel 115200.
- Vali galeriis **Loo pilt**, kirjuta oma soov, vali stiil ja vajuta **Loo ja kuva raamil**. Nupp **Paku idee** täidab ainult tekstivälja. Tekstisoov kasutab otse pildiloomise API-t, ilma mikrofonita ja Live’i avamata.
- **Lisa foto** avab failivalija ja lohistamise juhised. Kopeeri arvutis pilt näiteks Google Photosest ja kleebi veebilehele klahvidega Ctrl+V. Google’i kontot raamiga ei ühendata. Kui brauser ei paku pildi kopeerimist, laadi foto alla ning vali see failina.
- Galerii eelvaadet saab sirvida ekraani värskendamata. Vali **Saada raamile** või vali telefonist uus foto ja kohenda kadreeringut. Suurenduse liuguri vasak serv mahutab terve foto valgete äärtega. Seadetes asuv **Pööra raami 180°** muudab raami suunda ning värskendab ekraani.
- **Värvid** avab pilditöötluse valikud. Uuenduse järel on **Hübriidtöötlus ja värviparandused** välja lülitatud. Raam kasutab varasemat kuue värvi teisendust (Floyd–Steinberg) ilma heleduse, kontrasti ja värviküllastuse parandusteta. Salvestatud liugurite väärtused jäävad alles. Ekraan jääb taaskäivitamisel samaks. Sama foto kuvamiseks uute seadetega vajuta **Rakenda raamile**.
- **Variant C** lülitab sisse hübriidtöötluse ja valib värviküllastuseks +5%, heleduseks ja kontrastiks 0%. **Erksam** valib värviküllastuseks +32% ja kontrastiks +8%, jättes heleduse samaks. Varasema pildikuva taastamiseks eemalda linnuke. **Rakenda raamile** salvestab valiku kõigi fotode jaoks. Originaalfailid säilivad. Kuuevärvilisel e-paberil võib tulemus eelvaatest erineda.
- Avalehel avaneb **Galerii**. Kerides lisandub automaatselt kuni 12 fotot korraga ka lemmikutes, otsingutulemustes ja prügikastis. Otsing kasutab kogu kataloogi, sealhulgas veel kuvamata fotode andmeid. Süda lisab foto lemmikutesse või eemaldab selle sealt. **Lemmikud** filtreerib pilte. Klõps suurel eelvaatel avab foto andmed, allalaadimise ja prügikasti nupu. **Halda** lubab valida mitu fotot. Kerides jäävad **Valmis** ja **Kustuta** koos valitud fotode arvuga galerii ülaserva. Kustutamine vajab kinnitust ja raamil olev foto on hulgivalikus kaitstud. Seadetes asuvad **Kuva näidud** ja **Taasta foto** lülitavad andurivaadet.
- Praeguse foto eemaldamiseks vajuta korraks **KEY** ja ütle pärast piiksu „Kustuta praegu ees olev pilt“. Oota foto nimega kinnitusküsimus lõpuni ja vasta eraldi „jah“ või „jah, kustuta“. „Ei“, vaikus või KEY-ga vestluse katkestamine jätavad foto alles. Sama toimingu leiad veebis **Muuda** alt. Raam kuvab esmalt galeriis eelmise foto ja tõstab senise prügikasti alles pärast õnnestunud kuvamist. Ainsat raamil olevat fotot ja andurivaadet sel viisil eemaldada ei saa.
- **Prügikast** → **Taasta** toob foto koos andmete ja lemmikumärkega galeriisse tagasi, jättes ekraani samaks. Taastamiseks on aega 30 päeva.
- Otsi galeriist pealkirja või märksõnade järgi. Foto avamisel saad muuta välju **Pealkiri** ja **Märksõnad** ning valida **Salvesta**. See jätab ekraani ja JPEG-faili puutumata. **Kasuta pildisoovis** lisab teksti uue pildi sisestusväljale. Soovi saad enne tellimist muuta.
- Olemasoleva foto küsimiseks ütle pärast KEY-vajutust ja piiksu näiteks „Näita galeriist fotot Isane leevike lumisel oksal“. Otsing kasutab eesti keele tähti ja eelistab täpselt sobivat pealkirja. Võrdsete tulemuste korral võidab uuem foto. Kui galeriiotsing vastet ei leia, jääb senine foto ekraanile.
- Jaotises **Raami seaded → Seade** saad lülitada sisse või välja valiku **Kirjelda uusi fotosid automaatselt**. Kirjelduseta foto andmetes saad analüüsi ka ühekaupa käivitada. Samas jaotises näed viimase vestluse helipuhvri tühjenemisi ja suurimat saatmisjärjekorda. Need kaks näitu lähtestatakse taaskäivitusel.
- Ühenduse loomisel valib raam sama võrgunimega pääsupunktidest tugevaima. Jõudeolekus kontrollib raam järsku signaalilangust kord sekundis ja tavapärast nõrka levi viiesekundilise sammuga. Kolm järjestikust näitu −68 dBm või nõrgemad käivitavad otsingu. Raam vahetab pääsupunkti vähemalt 6 dB võidu korral. Otsingute vahe on vähemalt 30 sekundit. Wi-Fi seadetes näed pääsupunkti BSSID lõppu ja kanalit.
- KEY või PWR abil ärgates valib raam kõige tugevama signaaliga sobiva pääsupunkti. Kui ärkvel raami signaal langeb alla −75 dBm või nõrgeneb korraga vähemalt 12 dB, otsib raam paremat pääsupunkti ka enne tavapärase 30 sekundi möödumist. Samuti kontrollib raam võrku pärast Live’i ühenduse tõrget. Uus pääsupunkt peab olema vähemalt 6 dB tugevam. Tasulist vestlust automaatselt ei korrata. Raam kasutab värsket otsingutulemust või ootab poolelioleva otsingu lõppu. Uus otsing ja pääsupunkti vahetus võivad lisada mõne sekundi. Kontrolli ajal saad vestluse alustamise KEY-ga tühistada. Käimasoleva vestluse ajal raam pääsupunkte ei otsi.
- Akutoitel läheb raam kahe minuti tegevusetuse järel sügavasse unne. Raami äratab KEY, sellel plaadil ka lühike PWR-vajutus või USB-toite ühendamine. Oota Wi-Fi ühenduse taastumist ja vajuta vestluseks uuesti KEY. USB-toitel püsib veebiliides aktiivne.

## Märgutuled

| Tagumine tuli | Tähendus tavarežiimis |
| --- | --- |
| Punane põleb pidevalt | Aku laeb. |
| Roheline sähvatab iga 3 sekundi järel | Aku on USB-toitel täis või praktiliselt täis. |
| Punane sähvatab iga 3 sekundi järel | Raam töötab akul ja laetust on kuni 15%. |
| Punane vilgub kiiresti | Tõrge. Tuli vilgub kuni 10 sekundit. Vaata teadet veebis. |
| Roheline põleb pidevalt | Live edastab mikrofonist heli või käib kohalik mikrofonitest. |
| Roheline vilgub ühtlaselt | Käib pilditöötlus, ekraani värskendamine, uuenduse kontroll või paigaldus. |
| Roheline vilgub Wi-Fi seadistamisel | Aeglaselt seadistuse ajal, kiiresti KEY kinnitust oodates. |

**Praktiliselt täis** ilmub laadimise ajal kohe 100% juures või siis, kui raam on mõõtnud 99% vähemalt 15 minutit. Roheline sähvatus püsib laadimise ajal ka 98% juures. Alla 98% süttib uuesti punane. Laadija eemaldamisel arvestus lõpeb. **Aku täis** tähendab, et toitekiip kinnitas laadimise lõppu.

**Raami seaded → Seade → Märgutuled → Aku diagnostika** näitab aku pinget, toitekiibi tegelikku olekut, laadimisfaasi, voolupõhise lõpetamise seadet ja viimase kinnitatud täisoleku tuvastamise aega. Milliamprites on näidatud lõpetamise piir. Raam ei mõõda siin laadimisvoolu. Kinnitatud aeg säilib pärast taaskäivitust. Varasemate versioonide kohta ajalugu puudub.

Toimingute järel taastub aku märguanne. Tavalisel akutoitel ja sügavas unes on mõlemad tuled kustunud. Kui USB-toitel kumbki tuli ei põle, vaata seadetest, kas laadimine on peatunud, aku puudub või olek on teadmata.

**Vaikne** peidab aku ja töö märguanded. Vea korral vilgub punane kuni 3 sekundit. Mikrofon ja Wi-Fi seadistus on endiselt nähtavad. **Testi tulesid** süütab mõlemas režiimis esmalt rohelise ja siis punase, kumbagi 2 sekundiks. Mikrofon jääb testi ajal suletuks.

## Uues kohas ühendamine

1. Ärata raam vajadusel PWR või KEY abil. Oota käivitumise lõppu. Hoia ärkvel ja vabal raamil **BOOT** vähemalt viis sekundit all ning vabasta. Aeglase rohelise vilkumise ajal on seadistusvõrk avatud kuni viis minutit. Ekraanile jääb foto.
2. Raam otsib esmalt lähedal olevaid võrke. Mõne sekundi pärast vali telefonis **PhotoPainter-XXXX**. See ajutine võrk on paroolita ja lubab korraga ühe seadme. Ava telefoni pakutav võrku sisselogimise aken. Kui seda ei ilmu, püsi ühenduses internetita võrguga ja ava [192.168.4.1](http://192.168.4.1/).
3. Vajadusel vajuta **Otsi uuesti** või sisesta nimi valikust **Peidetud võrk**. Vali oma 2,4 GHz võrk, sisesta parool ja vajuta **Ühenda võrguga**. Kui leht küsib kinnitust ja roheline tuli vilgub kiiresti, vajuta **KEY** 30 sekundi jooksul korraks. See ei käivita vestlust. Kinnita ainult enda saadetud seadeid.
4. Õnnestumisel sulgub ajutine võrk. Vale parooli korral proovi uuesti. Telefoni ühendus võib kanali vahetumisel katkeda. Vajadusel ühendu seadistusvõrguga uuesti. **BOOT** katkestab ootel seadistuse ja raam proovib salvestatud võrke.
5. Ühendu telefoniga uude võrku ning ava [photopainter.local](http://photopainter.local/) või vaata uut aadressi ruuterist.

Seadistusrežiimis on tavaline veebiserver suletud. Fotod, salvestatud võrkude loend, OpenAI seaded ja uuendamine pole ajutise võrgu kaudu saadaval. Kasuta seda režiimi ainult usaldatud kohas. Avatud võrgu nime saab jäljendada ning HTTP kaudu laaditud lehe päritolu ei ole tõendatud.

## Andmed ja kasutuskulu

Live käivitub ainult nupuvajutusest. Kui Live’i seanss avaneb enne kohaliku tervituse lõppu, kuulub kattuv aeg tasulise vestluse sisse. Live’i ajal näitab püsiv roheline tuli mikrofoni heli saatmist OpenAI-le. Tavavestluses jõuab heli Live’ini ka siis, kui raam ise räägib. Raam kasutab kahte mikrofoni ja kõlarisse saadetava heli võrdlussignaali. Kohalik helitöötlus vähendab kaja ja taustamüra, eraldab heliallikaid ning reguleerib kõne tugevust. Kõlari dünaamikakontroll ja tipupiiraja piiravad valje helisid. Kustutamise kinnitusküsimuse ja toimingu lõputeate ajaks vaigistab raam sisendi. Raam ise ei salvesta kõnesalvestist. Vaikuse piir on 15 sekundit ja vestluse ülempiir viis minutit. Selge pildisooviga lõpetab raam Live'i ja ootab sulgemise kinnitust enne ühe pildipäringu tegemist. Live ja pildiloome on tasulised. Raamil pole pildiloome päevapiiri. Üks pildisoov töödeldakse korraga. Kehtivad teenusepakkuja hinnad ja kontopiirangud. Galerii sirvimine, tekstiotsing ja kirjelduste käsitsi muutmine toimivad kohapeal.

Kui automaatne kirjeldamine on sisse lülitatud, saadab raam pärast uue foto salvestamist OpenAI-le ühe 240 × 400 või 400 × 240 pikslise JPEG-koopia. See kehtib nii üles laaditud kui ka genereeritud piltidele. Üks tasuline analüüs annab korraga pealkirja, märksõnad ja kadreeringu. Ilma AI-ta valib raam uue foto lõike kohaliku kontrasti järgi. Uuel seadmel on automaatika vaikimisi väljas. Analüüsi tõrke korral säilib foto ja korduskatse saab teha foto andmetest. Kirjelduse olemasolul jätab raam analüüsi vahele.

Jõudeolekus loeb raam galerii tekstivihjed ükshaaval mällu. Pärast lühikest KEY-vajutust valmistab raam heli ette ja loob samal ajal turvalise võrguühenduse. Live’i seanss algab siis, kui mõlemad on valmis.

Live’i algsõnum ei sisalda galerii kirjeldusi. Kui küsid galerii kohta või viitad konkreetsele fotole, saab häälassistent küsida eraldi praeguse ja kuni 16 hiljutise foto pealkirju ja märksõnu, kokku kuni 2400 baiti. See hõlmab ka käsitsi muudetud teksti. Kustutamise kinnitamiseks saab Live foto nime. Uue pildi puhul on assistendil juhis kasutada varasema foto detaile ainult sinu selgel soovil. Kohalik häälpäringu vasteotsing hõlmab kogu galeriid.

Fotod salvestatakse microSD-kaardi kausta `/PainterAI` või kaardi puudumisel sisemällu. Kindlat fotode arvu piiri pole ja vanu fotosid ei kustutata automaatselt. Uue pildipäringu jaoks kontrollib raam enne alustamist, kas salvestusruumi jätkub ka suurima vastuse jaoks. Sama numbriga `.json`-failis on pealkiri, komadega eraldatud märksõnad ning automaatse kirjelduse ja lemmiku märked. Prügikastis on foto nimi kujul `<id>.<unix-aeg>.trash`. Ruumi vabaneb alles siis, kui raam kustutab vähemalt 30 päeva prügikastis olnud failid koos kirjeldustega. Kontroll toimub pärast võrgukella käivitumist ja seejärel kord tunnis, kui raam on ärkvel ja vaba. Ära kasuta seda kausta ainsa varukoopiana.

Olemasolevate piltide kontrollimiseks käivita `python3 tools/describe.py photopainter.local`. See loeb ainult kataloogi. Lisades argumendi `--apply`, käivitad tasulise analüüsi iga tühja kirjelduse jaoks. Skript ootab seadme vabanemist ja peatub vea korral.

Veebiliides on paroolita HTTP. Igaüks, kes pääseb koduvõrgus veebiliideseni, saab fotosid vaadata, vahetada ja kustutada ning tasulisi pilte tellida. Samuti saab ta API-võtme asendada või kustutada. Raam ei väljasta salvestatud võtit. Brauser krüptib uue API-võtme ja Wi-Fi parooli enne edastamist raami ühekordse avaliku võtmega. See kaitseb passiivse pealtkuulamise eest. HTTP-lehe päritolu ja seadme identiteeti brauser ei kinnita, seega tee muudatus ainult usaldatud võrgus. Ära suuna seda porti internetti. Wi-Fi parool ja API võti asuvad raami krüptimata NVS-mälus. Kasuta piiratud õigustega ajutist võtit ja tühista see enne raami loovutamist.

### Nelja töötluse võrdlus

Vali praeguse foto juures **Värvid → Võrdle nelja töötlust raamil**. Kui muutsid liugureid, rakenda muudatused esmalt või ava värvide dialoog uuesti. Raam teeb ühe täisvärskenduse ja näitab neljas veerandis sama lõiget. Kui töötlus on välja lülitatud, kasutatakse selles võrdluses neutraalseid värviseadeid. Võrdle taeva ühtlust, varjude detaile ja piirjooni tavaliselt vaatamiskauguselt.

| Asukoht | Töötlus |
| --- | --- |
| A · ülal vasakul | Floyd–Steinberg vahelduva reasuuna ja ümardatud veaga |
| B · ülal paremal | Jarvis–Judice–Ninke |
| C · all vasakul | Stucki |
| D · all paremal | Blue noise ehk sinise müra lävendimuster |

Valik **Värvid → Võrdle hübriidi (+5% ja +15%)** kasutab sama lõiget. A ja D on võrdluseks alati +15% küllastusega. Hübriid säilitab kontrastsetes kohtades Floyd–Steinbergi töötluse ning kasutab ühtlastel pindadel sinise müra mustrit. Üleminekut juhib heleduse vahemik 5 × 5 piksli ümbruses.

| Vasakul | Paremal |
| --- | --- |
| A · Floyd–Steinberg +15% | B · Hübriid +15% |
| C · Hübriid +5% | D · Blue noise +15% |

Veebis jääb näha lähtefoto. **Taasta foto** kuvab selle tavapärase töötlusega raamil. Võrdlus ei lisa galeriisse faili, ei kasuta OpenAI-d ega muuda vaikimisi töötlust. Slaidiesituse ajal lõpetab järgmine pildivahetus võrdluse. Lävendimustri saab taastoota käsuga `python3 tools/blue_noise.py`.

### Nutikas kadreering

Raam säilitab JPEG-faili ja salvestab fookusala sama foto JSON-faili väljale `crop`. Samas asendis näidatakse tervet pilti. Pööramine, slaidiesitus ja galerii sirvimine ei tee uusi OpenAI päringuid. Salvestatud fookus säilib ka foto pealkirja või lemmikumärke muutmisel.

Uue foto analüüs valib ühe fookuspunkti, eelistades nägu või looma pead. Teises asendis jääb foto pikast küljest nähtavale 36%. Varasematel fotodel kasutatakse salvestatud ala keskpunkti.

Raami eelvaates näed ekraani jaoks lõigatud pilti. **Foto andmed** näitab kogu galeriis salvestatud faili koos selle mõõtudega. Püstfoto puhul vali **Muuda rõhtvaate fookust** ja rõhtfoto puhul **Muuda püstvaate fookust**. Puuduta olulist kohta või lohista heledat ala ja vali **Salvesta**. Selle foto automaatse lõike saad taastada valikuga **Taasta automaatne**. Kui foto on parajasti raamil kärbituna, värskendatakse ekraani pärast salvestamist. Käsitsi valitud lõige säilib ka uue kirjelduse loomisel ja selle muutmine ei kasuta OpenAI-d.

**Saada raamile** kuvab olemasoleva foto. **Lisa ja kuva** lisab uue faili. Kui lisatav või avatud 800 × 480 või 480 × 800 foto sarnaneb brauserisse laaditud galerii mõne vanema foto lõikega, pakub veebileht võimalust avada algfoto. Võrdlus toimub brauseris. Kui soovid siiski luua uue faili, vali üleslaadimisel **Lisa koopiana**.

Varasemate fotode jaoks näitab `python3 tools/describe.py photopainter.local --crop-only` puuduva AI-kadreeringuga fotode arvu. Lisa `--apply`, et saata iga sellise aktiivse foto pisikoopia korra tasulisse analüüsi. Pealkirjad, märksõnad ja lemmikumärked säilivad. Prügikasti ei töödelda.

## GitHubi väljalasked

[Uusim stabiilne versioon](https://github.com/rihokirss/PhotoPainter/releases/latest) sisaldab rakendust `photopainter.bin` ja allkirjastatud kirjeldust `photopainter.manifest`. Need sobivad selle projekti partitsioonipaigutuse ja kontrollvõtmega raami uuendamiseks. Esmakordne paigaldus vajab ka sobivat alglaadurit ja partitsioonitabelit. Varasema PhotoPainteri tarkvaraga raam vajab ühe korra käsitsi allkirjastatud Wi-Fi uuendust.

**Raami seaded → Seade → Püsivara** näitab versiooni ja viimast kontrolli. **Kontrolli kohe** paigaldab sobiva uuema versiooni kohe ja raam taaskäivitub. Automaatne kontroll toimub 24 tundi pärast viimast katset, kui raam on vähemalt 30 sekundit tegevuseta ning Wi-Fi ja kell töötavad. Akul ärkab raam selleks taimeriga. Uuendamiseks peab olema ühendatud USB-toide või akul vähemalt 40% laetust. Kui GitHub pole kättesaadav, saad kontrolli käsitsi korrata. Raam ei vaja GitHubi võtit ega arvutit.

Raam kontrollib kõigepealt väljalaske allkirja, mudelit ja kasvavat versiooninumbrit. Seejärel laadib ta sama versiooni rakenduse PSRAM-i ja võrdleb suurust ning SHA-256 räsi. Alles siis kirjutab raam rakenduse vabasse OTA-pessa. Arendajaversioone ja eelmisi versioone automaatselt ei paigaldata. Kontrolli või allalaadimise tõrke korral jätkab senine rakendus. Uue versiooni käivitumist tuleb kontrollida eraldi.

### Uue versiooni avaldamine

1. Suurenda failis `src/release.h` väärtust `PAINTER_VERSION`, näiteks `1.0.1`. Iga osa on täisarv 0–999 ilma algusnullideta.
2. Käivita testid. Tee commit ja lükka see GitHubi harusse `main`.
3. Käivita allolev käsk arvutis, kus on PlatformIO, GitHub CLI, OpenSSL ja selle projekti privaatvõti.

```sh
python3 tools/release.py --publish --notes "Kirjelda selles versioonis tehtud muudatusi"
```

Skript ehitab rakenduse, kontrollib avalikku võtit, allkirjastab kirjelduse kohalikus arvutis ning loob GitHubis märgendi ja stabiilse väljalaske koos mõlema failiga. Ainult märgendi või tühja väljalaske lisamisest ei piisa. Prooviks kasuta `python3 tools/release.py` ilma avaldamise parameetrita. Failid asuvad kaustas `.pio/release/`. Hoia privaatvõti Gitist ja GitHubist väljas. Iseseisva koopia haldamiseks kasuta enda võtmepaari ja muuda repositooriumi aadressi failides `src/release.cpp` ja `tools/release.py` enne esmast paigaldust.

## Uuendamine Wi-Fi kaudu

Ärata vajadusel raam KEY-nupuga ja oota, kuni see on võrgus ja tegevus lõpetatud. Hoia uuendamise ajal toide ühendatud või veendu, et akul on piisavalt laetust. Käivita projekti juurkaustas järgmised käsud.

```sh
pio run
python3 tools/update.py photopainter.local
```

Uuendaja vajab Python 3 ja OpenSSL-i. Privaatvõtme asukoht on `~/.local/share/photopainter/update-key.pem`. Hoia võtmest kaitstud varukoopiat väljaspool projekti. Raamil on ainult avalik võti. Skript allkirjastab ühekordse kontrollväärtuse, rakenduse pikkuse ja SHA-256 räsi. Raam kontrollib allkirja, kirjutab rakenduse teise partitsiooni ja kontrollib enne ümberlülitamist faili terviklust. Skript võrdleb pärast taaskäivitust partitsiooni ja rakenduse tunnust. Failiedastus toimub koduvõrgus HTTP kaudu. USB-d on endiselt vaja partitsioonitabeli muutmiseks, võtme kaotuse korral või käivitumatu tarkvara taastamiseks.

## Arendus

Riistvara mõõtmised, varasemate vigade põhjused ja korduskatsed on kirjas [PhotoPainteri kontrolljuhendis](docs/PhotoPainter.md).

| Muudatus | Alusta siit |
| --- | --- |
| Käivitus, olek, uni, Wi-Fi | `src/frame.cpp`, `src/slideshow.h`, `src/network.cpp`, `src/wifi_setup.cpp`, `src/roaming.h`, `src/wifi_profile.h` |
| Nupud ja pikad tööd | `src/controls.cpp`, `src/key_button.h`, `src/jobs.h`, `src/workflows.cpp` |
| Ekraan ja pilditöötlus | `src/panel.cpp`, `src/photo.cpp`, `src/dither.cpp`, `src/ink.h`, `src/smart_crop.h`, `src/room.cpp` |
| Salvestus, kirjeldused, otsing | `src/gallery.cpp`, `src/catalog.cpp`, `src/photo_search.h`, `src/voice_hints.h`, `src/trash.h` |
| Helikiibid ja kohalik helitöötlus | `src/board.cpp`, `src/audio_io.h`, `src/audio_rate.h`, `src/voice_dsp.cpp`, `tools/esp_sr.py` |
| Live ja selle tööriistad | `src/live.cpp`, `src/greeting.cpp`, `src/greeting.h`, `assets/hello*.pcm`, `src/live_input.h`, `src/playback.h`, `src/delete_confirmation.h`, `assets/session.json` |
| Pildiloome ja fotode kirjeldamine | `src/image_generation.cpp`, `src/photo_prompts.h`, `src/vision.cpp`, `src/openai_http.cpp` |
| OpenAI võtme haldus | `web/key.js`, `src/key_transport.cpp`, `src/key_settings.cpp`, `src/openai_http.cpp` |
| HTTP ja allkirjastatud uuendused | `src/portal.cpp`, `src/ota.cpp`, `tools/update.py` |
| Brauser | `web/index.html`, `web/style.css`, `web/frame.js`, `web/gallery.js`, `web/editor.js`, `web/settings.js`, `web/settings.css`, `web/wifi.js`, `web/wifi.html`, `web/setup.html`, `web/seal.js` |

Pika toimingu lisamisel määra uus `Action`, valideeri sisend HTTP-päringu või nupu juures ning käivita töö põhitsüklis. Edu ja tõrke korral lõpeta töö funktsiooniga `finish`. Korraga tohib töötada üks ekraani, heli või salvestust muutev käsk. Kataloogi muutmisel suurenda versiooni, et brauser andmed uuesti loeks. Veebifailid ühendab ja tihendab ehitamise ajal `tools/bundle.py`.

Kohalikud testid ei vaja raami ega API-võtit. Pildisoovi test kasutab ArduinoJsoni päiseid, mille paigaldab esimene `pio run`. Brauseritest eeldab Node.js 20 või uuemat ning Chromiumi. Paigalda sõltuvused käsuga `npm ci` ja vajadusel brauser käsuga `npx playwright install chromium`. Vajadusel määra brauseri tee keskkonnamuutujaga `CHROMIUM`.

```sh
g++ -std=c++17 -Wall -Wextra -pedantic -Itests/host -Isrc tests/dither.cpp src/dither.cpp -o /tmp/pp-dither && /tmp/pp-dither
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/smart_crop.cpp -o /tmp/pp-crop && /tmp/pp-crop
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/indicators.cpp -o /tmp/pp-indicators && /tmp/pp-indicators
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/release.cpp -o /tmp/pp-release && /tmp/pp-release
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/audio.cpp -o /tmp/photopainter-audio
/tmp/photopainter-audio
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc -I.pio/libdeps/photopainter/ArduinoJson/src tests/photo_prompts.cpp -o /tmp/pp-prompts && /tmp/pp-prompts
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/voice_hints.cpp -o /tmp/photopainter-voice-hints
/tmp/photopainter-voice-hints
g++ -std=c++14 -Wall -Wextra -pedantic -Itests/wifi -Isrc tests/roaming.cpp -o /tmp/photopainter-roaming
/tmp/photopainter-roaming
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/logic.cpp -o /tmp/photopainter-logic
/tmp/photopainter-logic
g++ -std=c++14 -Wall -Wextra -pedantic -Isrc tests/slideshow.cpp -o /tmp/pp-slideshow && /tmp/pp-slideshow
g++ -std=c++17 -Wall -Wextra -pedantic -Itests/host -Isrc tests/room.cpp src/room.cpp -o /tmp/photopainter-room
/tmp/photopainter-room
python3 tests/describe.py
npm test
```

Brauser kasutab lokaalselt kaasatud [TweetNaCl.js](https://github.com/dchest/tweetnacl-js) versiooni 1.0.3. Fail `web/tweetnacl.min.js` pärineb npm-paketi `tweetnacl` failist `nacl-fast.min.js` ([litsents](docs/TweetNaCl-LICENSE.txt)). Seadmes kasutatakse ESP32 SDK libsodiumi.

Projekt kasutab PlatformIO-d. Esimesel ehitusel laadib `tools/esp_sr.py` GitHubist [ESP-SR 1.6.0](https://github.com/espressif/esp-sr/tree/34ee0895960729a842486e8bebfd2b52006c51fe) vajalikud failid kataloogi `.pio/esp-sr` ja kontrollib iga faili SHA-256 räsi. See versioon sobib Arduino ESP-IDF 4.4 alusega. Püsivara levitamisel lisa [Espressifi litsents](https://github.com/espressif/esp-sr/blob/34ee0895960729a842486e8bebfd2b52006c51fe/LICENSE). Ehitamiseks käivita projekti juurkaustas `pio run`. Kontrolli enne paigaldamist seadme porti ja tee algsest välkmälust varukoopia. Partitsioonide paigutus erineb tehase tarkvarast. Esmapaigaldusel kirjutab `pio run -t upload` ka alglaaduri ja partitsioonitabeli. OTA algseisu taastamiseks tuleb tühjendada üksnes otadata ala aadressil 0x400000 pikkusega 0x2000, et alglaadur valiks tehasepartitsiooni. Tavalise Wi-Fi uuendamise korral ei ole seda vaja.

Andurivaate kujundus ja numbrid asuvad failis `assets/room.bin`. Küljenduse muutmisel saab selle uuesti luua käsuga `node tools/room.cjs`. Vajalikud on Playwright, Chromium ja DejaVu Sans.

AXP2101-ga PhotoPainteril toidab väljund ALDO3 helikiibe ja ALDO4 ekraani. Pärast täielikku voolukatkestust võivad nende sätted lähtestuda. Püsivara seab mõlemad väljundid 3,3 voldile ning kontrollib seadeid uuesti enne kasutamist. Jadapordi käsk `status` näitab nii käivitumisel loetud kui ka kehtivaid pingesätteid.

Wi-Fi või API võtme vahetamiseks ühenda USB-andmekaabel, sulge jadapordi monitor ning käivita `uv run tools/configure.py --port /dev/ttyACM0`. Sisesta võrgu nimi, parool ja võti viipadele. USB kaudu algseadistamine asendab kogu salvestatud võrkude loendi ühe võrguga. Seade taaskäivitub pärast salvestamist. WSL-is peab USB-seade olema Linuxile edasi antud ja kasutajal peab olema pordile ligipääs.

[Waveshare'i riistvarajuhend](https://docs.waveshare.com/ESP32-S3-PhotoPainter) · [OpenAI Live](https://developers.openai.com/api/docs/guides/live)

### Mikrofonide kontroll USB kaudu

Tavalises püsivaras on saadaval KEY-nupu mikrofonitest ja veebis viimase mõõtmise koondnäidud. USB-testide lisamiseks ainult prooviversiooni ehita käsuga `PLATFORMIO_BUILD_FLAGS=-DPHOTOPAINTER_AUDIO_DIAGNOSTICS pio run`. Saada jadaporti kiirusel 115200 käsk koos reavahetusega. Mõlemad katsed töötavad kohapeal, esitavad lühikesi testhelisid ja väljastavad mõõtmistulemused.

- `speaker` kontrollib viiel sagedusel mikrofone ja MIC3 võrdlussignaali. Viimase sammuna lülitab ta kõlarivõimendi korraks välja. MIC3-l peab toon alles jääma.
- `duplex` võrdleb sama testheli summutust ilma võrdlussignaalita ja koos sellega. Vaata [tulemuste tõlgendust](docs/PhotoPainter.md#kohaliku-helitöötluse-kontroll).
