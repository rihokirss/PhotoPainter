# Koidik V3 · PhotoPainter Rev2.1

[Laadi alla V3 STL-komplekt](Koidik-V3-STL.zip) · [Mõõdušabloon 1:1](kontroll.pdf) · [Üksikud STL-failid](print/)

![Koidik V3 eest ja tagant](vaade.png)

Kaheosaline prooviraam Prusa MINI+ jaoks. Eest vaadates on ülemise vasaku ja alumise parema nurga raadius 18 mm, teistel nurkadel 3,5 mm. Esikülg on kogu ulatuses tasane. Välismõõdud 147,9 × 208,9 mm, korpus 18,2 mm, alumise kaane kohal 19,8 mm ja jalaga 67,2 mm. Valge kandur 128 × 189 mm. Esipinnast vahtplastini 14 mm ja nupu tipuni 18 mm. Nupu nimikõrgus kaane kohal on 2,2 mm. Originaalmooduli kruvid jäävad paika. Uus raam, kaas ja jalg käivad kokku ilma lisakruvide ja liimita.

## Kui täide jookseb pildiavasse

Kui mõlema haru otsad ja ava tagaserv nihkuvad korraga ette, kontrolli enne uut raamiprinti Y-telje liikumist ja detaili nakkumist. Lase printeril jahtuda, lülita see välja ja liiguta alust aeglaselt kogu käigu ulatuses. Eemalda plastijäägid, kontrolli kaabli liikumisruumi, teraslehe asendit, rihma ja rihmaratta kinnitust. Vaata [Prusa juhendit](https://help.prusa3d.com/article/layer-shifting_2020).

Prindi proovid/nihketest.stl ühe mudelina 100% mõõtkavas kõiki viit ruutu kihtide kaupa koos. Säilita asetus, ära paiguta ruute eraldi ümber. Kasuta MINI+ profiili, 0,20 mm kihti ja 0,4 mm düüsi. Tugesid ega nakkeserva ei ole vaja. Esimesed kaks kihti moodustavad 16 mm ruudu, ülejäänud 14 kihti 12 mm ruudu. Iga ruudu igal küljel peaks olema 2 mm aste. Ühe ruudu lahtitulekul kontrolli esimest kihti. Kui leht ja kõik alused püsivad paigal, aga kõigi ruutude ülaosad nihkuvad samas suunas, kontrolli vastava telje ajamit. Katkesta test esimese nihke korral. Katse ei välista ainult pika prindi ajal tekkivat viga.

## Ühe külje proov

Prindi ainult **proovid/liiteproov.stl**. Failis on kuus eraldi detaili, mis mahuvad 66 × 67 mm alale. Jäta need algasendisse. Vali 0,4 mm düüs, 0,20 mm kiht ka esimesel kihil, neli perimeetrit, 100% sirgjooneline täide, väline 3 mm nakkeserv (brim) ja tugedeta print. Eemalda nakkeserv ka võtme otstelt. Proov kulutab viilutuse järgi umbes 11,5 cm³ materjali.

![Külje koostamine](liide.png)

Aseta sile esikülg lauale ja lükka otsad kokku. Pane 27 mm pikkune liblikakujuline võti tagant ühisesse süvendisse. Võti jääb servast 0,25 mm madalamale. Joonda kaanetüki mõlemad avad ja suru sisse kaks tihvti. Kontrolli, et liide ei avaneks kergel tõmbel ega nihkuks painutamisel. Kui osad loksuvad, pragunevad või vajavad jõudu, jäta elektroonika välja. Proov kontrollib liidet, kogu raami stabiilsus vajab hiljem eraldi katset.

V3 esiraami liide asub keskkoha lähedal ning selle kohal on ülemise tagakaane tugevdused. Ära sega neid eelmise mudeliga. Varem prinditud jalg ja klõpstihvtid on sama kujuga. Kasuta ainult terveid ja hästi istuvaid osi.

## Kui seinas tekib aste või siseküljel on lahtised niidid

Võrdle vastaskülgede sirgeid seinu samal kõrgusel. Mõõda joonlaua kõrval, kas sein nihkub järsult samas suunas ka vastasküljel. Kui muudatus ulatub läbi terve kihi ja PrusaSliceri eelvaates seal astet pole, kontrolli enne korduskatset aluse paigalpüsimist, nurkade kerkimist ja telgede vaba liikumist. Ainult õõnsuse kohal rippuvate joonte korral vaata eelmise kihi tuge ja prindiasendit. Kui välisseinas on tühikuid ka sirgel lõigul, kontrolli materjali ühtlast väljumist. Ära paigalda kahjustatud osa. Korda kõigepealt liiteproovi. See ulatub raami täiskõrguseni, kuid ei välista pika detaili kaardumist.

## Enne suuremat printi

1. Prindi kontroll.pdf A4-le 100% suuruses. Kontrolljoon peab olema 50 mm. Vaata tagant, kõlar üleval. Joonda punktiir kanduri servadega. Kontrolli avasid ja küljesälke. Punase märgi kanduri sisse jääv osa peab mahtuma sälku. Avad ja sälgud on hinnatud fotodelt. Neli 8 mm laiust juhtkeelt ulatuvad nimimõõtudel 1 mm kanduri servast sisse, nende keskmed on 26,5 mm vastavast otsast. Alumist keskmist sälku ei kasutata.
2. Prindi proovid/test-notch.stl, proovid/test-lid.stl ja üks print/clip.stl. Proovi esmalt ainult raamijuppi kanduri sälgul. Esiserv peab istuma vabalt. Katseta klõpsu seadmest eraldi. Pane kaanetükk raamijupi peale, avad kohakuti. Suru tihvt harud ees pesasse. Pea peab jääma lapiti vastu kaant ning tihvt peab vastu pidama kergele tõmbele. Eemaldamiseks tõsta pead plastkiiluga vaheldumisi mõlemast otsast. Kui tihvt kiilub kinni või tuleb ise välja, ära paigalda seadet.
3. Kui pead liiteproovist ühe detaili uuesti printima, kasuta faile test-upper.stl, test-base.stl, test-bridge.stl, brace.stl ja clip.stl. Võtme küljelõtk on 0,20 mm.
4. Katseta jalga alusel test-pivot.stl. Pane stand.stl ümar ava teljele, väike piirikutihvt kaarjasse pilusse ning vedrukeele ots süvendisse. Suru üks clip.stl telje ristkülikukujulisse avasse. Tihvti pea toetub telje otsale ja jätab jalale 0,3 mm liikumisvaru. Pööra jalga käsitsi 20 korda. Kontrolli, et mõlemad asendid püsivad, vedrukeel ei valgene ja tihvt ei tõuse. Lõplikus koostus kasuta värskeid tihvte.

## Prinditavad osad

Prindi upper.stl, base.stl, back-top.stl, back-base.stl, stand.stl ja kinnitused.stl igaüks üks kord. Kinnituste komplektis on kaks võtit ja 14 tihvti. Üksikfailid brace.stl ja clip.stl on varuosade jaoks. Kümme kinnitavad tagakaaned ja üks jala. Kolm jäävad varuks. Kõik failid on prindiasendis. Prindi suuremad detailid eraldi. Lähtevalik on 0,4 mm düüs, 0,2 mm kiht ka esimesel kihil ja tugedeta print. Vali neli perimeetrit ja 3 mm väline nakkeserv. Võtmed ja tihvtid prindi 100% täitega, ülejäänud osad 25% sirgjoonelise täitega. Klõpstihvtidele ja jalale eelista PETG-d ning nelja perimeetrit. Hoia harude pilud lahti.

- upper.stl ja base.stl on esipinnaga vastu alust. Eelvaate värvid on sügav sinakasroheline ja põletatud savi. Mõlemad pooled võib ka ühes toonis printida. Eelvaate maastik kujutab ekraanipilti.
- back-top.stl ja back-base.stl aseta lapiti, telg üles. Ülemine tagakaas ühendab esiraami pooled üle liitekoha.
- stand.stl ja clip.stl prindi olemasolevas asendis. Tihvt on küljel, et harud painduksid prindikihi tasapinnas.

## Kokkupanek

Paigalda jalg esmalt alumisele kaanele nagu proovitükil. Lülita seade välja ja eemalda USB. Ühenda esiraami pooled tasasel pinnal ja paigalda mõlemad võtmed tagant nagu liiteproovil. Aseta moodul tagant sisse, kõlar üleval. Sälgud joondavad mooduli, lukustuvad tihvtid haaravad prinditud külgseintest. Ära kärbi kandurit ega suru paneeli. Kontrolli, et kanduri kruvipead, kaabel ja aku ei jää surve alla. Kui kaas ei istu vabalt tehase vahtplastil, ära suru seda tihvtidega kinni. Kinnita ülemine kaas kuue ja alumine nelja tihvtiga. Katseta nuppude käiku, USB-pistikut ja heli.

Asendi muutmiseks tõsta raam üles ja pööra jalga 90° kuni klõpsuni. Tagant vaadates on jalg püstasendis all ja rõhtasendis paremal. Arvutuslik kalle on umbes 8°. Kontrolli mõlemat asendit, toetades esialgu raami käega.

PrusaSlicer 2.7.2 testviilutuses jäid raamipooled koos 3 mm nakkeservaga 154 × 113 mm sisse. Prindi 100% mõõtkavas. Esiraami mõlema poole pikk külg peab jääma piki X-telge. Ära pööra paigutust 90 kraadi. Vali oma printeri ja materjali profiil.

V3 on füüsiliselt katsetamata. Geomeetriakontroll hõlmab STL-ide suletust, üleulatuvaid pindu, nimimõõtudel sobivust ja pöörde ajal 1 mm painutatud vedrukeele ruumi. Kinnitusjõud, tegelik sobivus ja vastupidavus vajavad prooviprinti. Failid taastab käsk `uv run frame.py`. Sälkude asukohta saab muuta parameetriga notch_y ja juhtkeeli parameetritega key_w ning key_in.
