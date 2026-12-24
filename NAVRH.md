# KOPEME, KÁMO! Továrna

Závod 1 na 1. Prvních asi 5 minut kopeš ručně, potom hlavně stavíš, řídíš a obchoduješ. Vyhraje, kdo se první dostane z hory.

## Pravidla návrhu

- **Cesta ven je cíl továrny.** Tunel razí razicí štít. Každá ze 7 vrstev chce jiné výrobky, takže se linka musí pořád předělávat.
- **Volné stavění.** Každý začíná v malé jeskyni (asi 11 × 7 polí) a prokopává se horou 64 × 48 polí. Dopravníky, rozdělovače, třídiče, vrtáky a stroje si pokládá a otáčí sám.
- **Závod jako speedrun.** Oba mají stejnou horu, měří se čas a milníky, a kdo dřív najde a využije zkratku, vede.
- **Ložiska jsou v podlaze, většina ještě schovaná ve skále,** a postupně slábnou. Vrták se pak vyplatí přesunout.
- **Stejná pravidla pro oba.** Žádná rozdílná řemesla. Liší se jen to, co si kdo postaví a jaké karty si vybere. Obchodovat a smlouvat jde pořád.
- **Každá hora hraje jinak.** Jiné vlastnosti, jiné zboží do vrstev a jiné karty na výběr.
- **Všichni roboti jsou v jednom menu**, včetně vrtáku a vozíku. Každému se určí práce.
- **Srozumitelnost.** Stroj ukazuje, proč stojí: nemá materiál, nemá kam dávat, nebo nemá proud.

## Co je hotové

- [x] 1. Jádro továrny: pásy, stroje, recepty, proud, štít, obchod. Zkouška `Tools/test_factory.cpp`
- [x] 2. Hala ve hře: větší plocha, mřížka, ložiska, zeď se štítem
- [x] 3. Stavění: průhledný náhled, otáčení, bourání, tažení pásů, výběr stavby
- [x] 4. Vzhled strojů a věci jedoucí po pásech
- [x] 5. Přenos továrny po síti a ukládání do nové pozice
- [x] 6. Ruční začátek: krumpáč, batoh, první prodej, první vrták do 5 minut
- [x] 7. Roboti v jednom menu: kopáč, nosič, stavitel, opravář, vrták, vozík; přidělení práce
- [x] 8. Obchod: nabídka, protinabídka, přijetí, zboží za peníze i za zboží
- [x] 9. Výzkum a vylepšení strojů
- [x] 10. Události, aby nebyla nuda: poruchy, bohatá žíla, zakázky, zával
- [x] 11. Nápověda v prvních minutách
- [x] 12. Vyvážení délky a zabalení na plochu (`KOPEME-KAMO-TOVARNA`)

## Co z toho udělá pecku (schváleno, doplnit k bodům výše)

- [x] A. **Rozšiřování haly.** Za stěnami jsou uzavřené jeskyně. Náložemi se odstřelí a odkryjí nové místo, ložiska nebo vzácný nález.
- [x] B. (Nahrazeno kartami.) **Volba specializace.** Ve výzkumu si hráč vybere jednu ze tří cest: hutník, strojař, obchodník. Soupeř má proto důvod kupovat jeho výrobky.
- [x] C. **Živá burza.** Výkupní cena klesá, když prodáváš pořád totéž, a zase roste. Vyplatí se střídat výrobu.
- [x] D. **Smlouvy.** Hráči se dohodnou na pravidelné dodávce, třeba 20 uhlí každou minutu za danou cenu. Za nedodání je pokuta ze zálohy.
- [x] E. **Podzemní pásy a zvedák**, aby šly linky křížit.
- [x] F. **Roboti se učí.** Práce jim přidává zkušenost v oboru, takže se vyplatí nechat je specializované.
- [x] G. **Přehled výroby.** Kolik čeho za minutu vzniká, kde linka vázne a kolik zbývá štítu.
- [x] H. **Společný projekt.** Občas zával nebo zakázka, kterou zvládnou jen oba dohromady a rozdělí si odměnu.

## Vylepšení po prvním zabalení

- [x] Poruchy, zakázky, zával a odstřel jsou vidět ve světě a mají zkoušku přímo ve hře (`-KopBot=facevent`).
- [x] Ložisko objevené odstřelem se nakreslí. Dřív bylo neviditelné.
- [x] Celý závod bez přeskakování v simulaci (`Tools/sim_race.ps1`): 12 z 12 došlo do konce, 55 až 81 minut, obě strany podobně.
- [x] Pásy se na křižovatce střídají, plný sklad pás nezablokuje a štít přebytek pošle do skladu.
- [x] Limit zásoby: stroj u skladu i jeho nosič přestanou, když je výrobků dost (na začátku 200, jde změnit).
- [x] Tipy na obchod na jedno kliknutí, běžná cena u každé nabídky a varování, když prodáváš něco, co budeš sám potřebovat.
- [x] (Zrušeno, nebylo to férové.) Řemesla: stavař (cihly, obvody, výztuže) a mechanik (kola, motory, vrtné hlavy, nálože) mají ze stejného materiálu dvojnásobek. Od 2. vrstvy chce štít vždy zboží obou.
  Simulace: závod 45 až 67 minut, strany vyrovnané (46 a 44 min). Kdo spoléhá na druhého, obchoduje asi 30 až 60krát za závod, předtím 3 až 7krát. Celkový čas to ale nezkracuje a dlouhé čekání na druhého zdržuje.
- [x] Zvuky továrny: vrták, pec, montáž, generátor, roboti, prodej a štít. Vyrábí je `Tools/synth.py`, hlasitost je v pauze.
- [x] Rádce po celou hru: jedna věta o tom, co je zrovna nejdůležitější. V simulaci se začátečník, který od 2. vrstvy dělá jen to, co rádce řekne, dostal ven v 6 ze 6 závodů za 98 až 139 minut.
- [x] Nový vzhled (Přání: UI, inventáře a grafika nic moc): věci, stroje a roboti jako obrázky, sklad s batohem pod I, přepracovaná všechna menu i hlavní nabídka, nové modely, stěny, světlo a stíny. V pauze přepínač hezká / rychlá grafika.

## Velká hora (Přání: „chtěl mít možnost rozšiřovat“, „začátek malinký“, „styl minecraft speedrun“)

- [x] Skála se kope ručně, razicím robotem nebo náloží. Čtyři tvrdosti, žula chce lepší nástroj.
- [x] Štít po každé vrstvě popojede o 6 polí dál.
- [x] Mapa hory (M): kam mají razit roboti, nálezy, směry sond, tabulka milníků obou hráčů nebo vlastního rekordu.
- [x] Nálezy: bedna, křišťálová jeskyně, skřet (výměna s náhodou, stejná řada pro oba), stará brána (přeskočí vrstvu), plyn.
- [x] Sólo: osobní rekord a „stejná hora znovu“.
- [x] Staré uložené továrny se načtou a jejich hala leží uvnitř nové hory.
- [x] Rádce pozná, že kámen mizí v cihlách nebo že je ložisko prázdné, a pošle hledat další.
  Simulace: zkušený hráč 44 až 73 minut, začátečník jen podle rádce 103 až 154 minut, 18 z 18 závodů došlo do konce.

Inspirace: MCSR Ranked (dva hráči, stejný seed, postup soupeře naživo) a běžná trasa speedrunu (sbírání, výměna s pigliny, pevnost, oči enderu).

## Férový závod, pokaždé jiný (Přání: „mechaniky tam musí být pro oba stejné“, „pokaždé to musí být trošku jiné“)

- [x] Oba mají stejná pravidla, stejné zakázky ve stejném pořadí a bohaté žíly losované stejně.
- [x] 11 vlastností hory, každá hora má dvě. Ukážou se na začátku, v přehledu a v mapě.
- [x] 4 podoby každé ze 7 vrstev.
- [x] 18 karet. Po každé vrstvě si hráč vybere jednu ze tří (K), kámoš vybírá ze stejných tří.
- [x] Místa, kde se štít příště zastaví, nejdou zastavět. Dřív by štít linku zboural.
- [x] Rádce při výpadku proudu bez uhlí pošle nejdřív pro uhlí, ne stavět další generátor.
  Simulace: 100 hor, 300 z 300 průchodů došlo do konce. Rychlý hráč 27 až 60 minut, klidný 36 až 71, začátečník jen podle rádce 53 až 137. Vlastnosti hory mění průměrný čas nejvýš o 4 %, karty nejvýš o 5 %.

## Co ještě není ověřené

- Jak zvuky opravdu znějí. Zkouška ověřila jen to, že se pouští.
- Spojení přes Steam mezi dvěma účty a počítači.
- Celý závod odehraný lidmi. Délku zatím známe jen ze simulace.

## Mimo rozsah zatím

Závod více než dvou hráčů. Stará verze hry zůstává zvlášť a beze změny.
