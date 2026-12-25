# KOPEME, KÁMO! • Cesta z hory

## Zahraj si hned · Sprint pro dva

**[Stáhnout Kopeme-Kamo.zip pro PC](https://raw.githubusercontent.com/TwendaCZ/kopeme-kamo/codex/mountain-escape/Web/Kopeme-Kamo.zip)**

Rozbal ZIP a otevři `Kopeme-Kamo.html` v Chromu nebo Edge s WebGL 2. Sprint je krátká 3D verze závodu pro klávesnici. Má vlastní pravidla a rekord. Nepotřebuje instalaci, Steam ani Unreal Engine.

1. **Každý na svém PC** – oba stáhněte stejnou verzi. První zvolí **Vytvořit závod** a pošle kód druhému soukromě. Druhý klikne na **Připojit se** a vloží kód. Po spojení začne odpočet. Na konci můžete oba potvrdit odvetu.
2. **Spolu na jednom PC** – vyberte **Dva na jednom PC**. Pro trénink slouží **Sólo na čas**. Oba režimy fungují i bez internetu.
3. **Jak vyhrát** – drž W, při každém úderu zamiř na zlato a po prvním prodeji kup za 4 Kč krumpáč. Zlato má trojnásobnou cenu i sílu. Plný batoh se sám prodá. Za pět zásahů zlata získáš odstřel. Až vykopeš poslední kámen, drž W dál a proběhni cílem.

| Akce ve Sprintu | Online, sólo a první hráč | Druhý na stejném PC |
|---|---|---|
| Běž a kopej | Drž W | Drž ↑ |
| Miř vlevo nebo vpravo, pusť pro střed | A / D | ← / → |
| Vrať se s částečným nákladem | S | ↓ |
| Odpal nálož u stěny | Q | Pravý Shift |
| Síla, batoh, vrták, vozík | 1–4 | 7–0 |

**Esc** pozastaví hru oběma hráčům. **M** přepíná zvuk. Online hra posílá šifrovaný průběh závodu přes veřejný server EMQX nebo HiveMQ. Dostupnost závisí na serveru a síti obou hráčů. Pokud se nespojíte, hostitel zvolí **Jiný server a nový kód** a pošle nový kód. Při krátkém výpadku nechte okna otevřená. Po zavření okna nebo obnovení stránky založte nový závod.

Pro vývoj Sprintu přejdi do `Web` a spusť `npm ci`, `npm test` a `npm run build`. Vznikne `dist/Kopeme-Kamo.html`. S nainstalovaným Chromem spustí `npm run check` místní zkoušku a `npm run check -- --online --full` celý závod a odvetu přes internet. Přidáním `--backup` vybereš druhý server. Při vydání zabal výsledný HTML soubor do `Web/Kopeme-Kamo.zip`.

---

## Původní hra v Unreal Engine

Následující návod patří k dlouhé hře v Unreal Engine 5.9. Sprint používá zjednodušené ovládání a kratší tunely. Uložené pozice mezi verzemi nelze přenášet.

Jsi uprostřed hory. V ruce máš lžičku. První záběr tě posune o 0,000000001 % blíž k dennímu světlu. Kopej před sebe, po jedné sbírej hroudy a po modrých šipkách je odnes k výkupu.

## Závod 1 na 1

1. Oba spusťte stejnou sestavenou verzi. Hostitel vybere **Hostovat závod 1 na 1** nebo **Pokračovat v závodě 1 na 1**. Přes Esc zkopíruje svůj kód pro Steam. Druhý hráč kód zadá v nabídce a klikne na **Připojit**. Na stejné síti můžete použít IP adresu.
2. Po načtení obou stran proběhne odpočet 3–2–1. Hostitel kope modrým tunelem na východ, soupeř oranžovým na západ. Oba se vracíte ke stejnému pultu uprostřed hory, ale každý má vlastní peníze, díly, zakázky, talenty a stroje.
3. **Vyhrává první hráč, který proběhne šachovnicí na konci svého tunelu.** Poslední kus může vytěžit robot. Na světlo musíš doběhnout sám. Čas a postup soupeře vidíš při hře, rekord najdeš pod Esc.
4. Odpojení v režimu 1 na 1 zastaví závod i obě flotily. Po návratu se znovu odpočítají tři sekundy.
5. Pro odvetu se oba vraťte k výkupu. Jeden stiskne **N**, druhý má 45 sekund na potvrzení stejnou klávesou. Vlastní hlas můžeš opětovným stiskem zrušit. Nové kolo smaže partu s výcvikem, vybavení, flotilu, rozpracované zakázky, díly a peníze obou stran. Po vyhraném závodě získají obě strany bonus za horu a plány podle velikosti vlastní flotily. Při předčasném restartu tyto bonusy nedostanete. Talenty a dosažené úrovně zůstanou.

## Parta a výbava

Stiskni **V** kdekoli v tunelu. Vyber položku číslem **1–8** nebo šipkami nahoru a dolů. **Enter** potvrdí nákup za koruny. Každá strana může najmout 24 lidí navíc ke 120 robotům. Lidé nepotřebují proud. Nábor platí na jednu horu, stejně jako výcvik a výbava.

| Volba | První nákup | Jak funguje |
|---|---:|---|
| 1 · Kopáč | 48 Kč | Až 8 lidí. Každý začíná s jedním záběrem za 5 sekund silou tvého nástroje. Hroudy zůstávají na zemi. |
| 2 · Nosič | 32 Kč | Až 8 lidí. Každý unese zpočátku 2 hroudy. Peníze dostaneš po návratu k pultu. Nosiči a kurýři sdílejí prioritu odvozu z nabídky B. |
| 3 · Předák | 420 Kč | Až 4 lidé. Když trefíš zlato, každý přidá 12 % síly tobě a kopáčům na 12 sekund. Každý stupeň výcviku přidá další 3 procentní body. Další zásah obnoví čas. |
| 4 · Obchodník | 950 Kč | Až 4 lidé. Každý přidá 5 % k tržbám včetně prodejů robotů. Zlomky koruny se přičtou k dalšímu prodeji. |
| 5 · Hrábě | 24 Kč | Každý stupeň přidá 35 cm dosahu a 1 hroudu na stisk E. Při kopání drž E, abys čerstvou hroudu v dosahu sebral rovnou do batohu. |
| 6 · Čelovka | 65 Kč | Každý stupeň zvětší poloměr zlatého terče o 5 cm. |
| 7 · Běžecké boty | 120 Kč | S nákladem v batohu každý stupeň přidá 15 % základní rychlosti. Bonusy za boty a talent se sčítají. |
| 8 · Roznětka | 280 Kč | Po zakoupení nabij odstřel čtyřmi ručními zásahy zlata. Zamiř a stiskni Q. Síla postupně roste z 5× na 13×. Uložíš až 3 nálože. Samotný odstřel další nálož nenabije. |

**U** zaplatí výcvik vybrané profese ze stejných dílů, jaké používáš pro roboty. Čtyři stupně výcviku platí pro celou profesi včetně dalších posil. Vybavení má pět stupňů. **X** pozastaví nebo znovu spustí práci vybraných kopáčů či nosičů. Naložení nosiči ještě doručí náklad. **V** nebo **Esc** nabídku zavře.

Pokud tě baví kopat, najmi za 32 Kč nosiče a zůstaň u stěny. Pokud radši sbíráš, našetři 48 Kč na kopáče. Když oba pracují spolu, můžeš se soustředit na zlato a zakázky.

## Velitelství flotily

Stiskni **B** kdekoli v tunelu. Každá strana může mít 120 robotů vedle původního vrtáku a vozíku. Každá prodaná hrouda přidá jeden díl. První kurýr stojí 140 Kč a 8 dílů, první horník 220 Kč a 12 dílů.

| Typ | Odemčení bez plánů | Co dělá |
|---|---:|---|
| 1 · Horník | Hned | Těží a nechává hroudy na zemi. Čtyři místa nechá pro hráče. |
| 2 · Kurýr | Hned | Sbírá náklad a prodává ho po návratu k pultu. |
| 3 · Skener | 3 roboti | Připravuje horníkům zlaté hroudy za trojnásobek. Ruční zlatý bod nechává hráči. |
| 4 · Třídič | 7 robotů | Zvyšuje hodnotu zpracované části nákladu o 50 %. |
| 5 · Mechanik | 9 robotů | Chladí i při přehřátí. Nedostatek proudu chlazení zpomalí. |
| 6 · Generátor | 12 robotů | Posiluje základní zdroj o výkonu 22 W. Nedostatek proudu roboty zpomalí. |
| 7 · Výrobník dílů | 24 robotů | Za zpracovanou hroudu přidá při prodeji druhý díl. |
| 8 · Demoliční robot | 40 robotů | Připraví odstřel o síle 12násobku základu nástroje. |

| Ve flotile | Akce |
|---|---|
| 1–8 nebo šipky nahoru a dolů | Vybrat typ |
| Enter / K | Koupit jednoho / až pět podle rozpočtu |
| U | Výzkum pro celý typ, až pět stupňů. Každý další stupeň stojí trojnásobek dílů. |
| X | Vypnout nebo zapnout skupinu. Vypnutí kurýři nejdřív vyloží náklad. |
| P | Dát přednost nejbližší hroudě, zlatu nebo nejdražší hroudě |
| O | Turbo na 18–30 sekund za díly. Zvedne výkon až o 75 % a přidá teplo. Po skončení potřebuje 45 sekund na obnovu. |
| B / Esc | Zavřít velitelství |

Pokud horníci čekají u plné stěny, přidej kurýry nebo jim zvětši kapacitu. Při nedostatku proudu vypni méně potřebné profese. Za přechod do další hory získáš jeden trvalý plán, se 40 roboty dva a se 100 tři. Každý plán zlepší výkon o 1,5 % a sníží počet robotů potřebných k odemčení profesí o jednoho. Limit je 40 plánů.

## První výprava

1. Spusť novou hru. Kopej do hnědé stěny před sebou levým tlačítkem myši.
2. U hroudy stiskni E nebo klávesu podrž a posbírej víc hroud po jedné. Do prvního batohu se vejdou čtyři.
3. Otoč se a po kolejích dojdi k tyrkysovému pultu. Klávesou E prodej celý batoh.
4. Za první 4 Kč si klávesou 1 kup krumpáč. Síla má 64 stupňů. Pokud máš ve starší pozici silnější nástroj, zůstane ti do konce hory.
5. Až uvidíš denní světlo, vyjdi ven. Můžeš zůstat, nebo po prodeji veškeré hlíny zahájit další horu. Za každou získáš trvale dalších 25 % základní síly. Začínáš zase se lžičkou a prázdnou peněženkou.

| Klávesa | Akce |
|---|---|
| WASD, mezerník | Pohyb a skok |
| Levé tlačítko | Držením opakovaně kopeš |
| E | Sebrat jednu hroudu, u pultu prodat náklad |
| 1–4 u pultu | Síla, batoh, rychlost kopání, rychlost chůze |
| 5 / 6 u pultu | Koupit nebo vylepšit vrtacího robota / vozík |
| R | Pozastavit nebo zapnout vrtacího robota |
| F | Poslat naložený vozík k výkupu i s částečným nákladem |
| H | Po vyložení zaparkovat vozík nebo ho znovu vyslat do tunelu |
| T, potom 1–6 | Otevřít talenty a utratit bod pro celou partu |
| V | Otevřít nábor, výcvik a obchod s výbavou |
| Q | Odpálit nabitou nálož u stěny |
| B | Otevřít velitelství flotily |
| N | V závodě hlasovat u pultu, při samostatné hře za východem začít další horu |
| Esc | Nabídka a odchod |

## Zlato a zakázky

Po prvním prodeji se na stěně objeví zlato. Zamiř na něj, až se u zaměřovače ukáže **×3**. Když se trefíš, vypadne zlatá hrouda. U výkupu za ni dostaneš trojnásobek běžné ceny a 5 XP navíc. Vrtací robot zlato neodkryje, ale vozík ho umí odvézt. Zlatý bod se posune až po zásahu. Nemusíš spěchat.

Po prodeji čtyř hroud získá parta první zakázku na dvě zlaté hroudy. Jejich prodej se započítá i při odvozu vozíkem. U zakázky na prodej z batohu musí náklad k pultu přinést hráč. Tyto zakázky postupně rostou až na 36 hroud. Klávesou H můžeš mezitím vozík zaparkovat. Za dokončení dostane celá parta peníze a XP. Odměna je vidět v dílně a v přehledu talentů. Zakázky jsou dobrovolné, bez časového limitu a každá hora začíná s novou sérií.

## Roboti a talenty

První čtyři ručně vykopané a prodané hroudy dají 16 XP a první bod talentu. Za vlastní záběr dostaneš 1 XP a za každou ručně prodanou hroudu další 3 XP. Každá hrouda prodaná vozíkem, kurýrem nebo nosičem přidá 1 XP. Při odkrytí každé ze sedmi minerálních žil získá parta jednorázovou odměnu.

Za 96 Kč si můžeš pořídit vozík. Sbírá volné hroudy a odváží je k pultu, takže můžeš zůstat u stěny. Za 160 Kč pořídíš vrtacího robota. Kope po tvém boku a nechává hlínu na zemi. Když se podlaha zaplní, počká, až se uvolní místo. Oba stroje mají deset stupňů a pracují jen v běžící hře.

Talenty mají tři větve. V každé odemkneš druhou dovednost po třech bodech v první.

- **Kopání** přidává sílu a rychlost ručního kopání.
- **Přeprava** zvětšuje batoh a zrychluje chůzi.
- **Automatizace** zvyšuje výkon vrtacího robota a kapacitu vozíku.

Do další hory si přeneseš úroveň, XP, volné body a všechny talenty. Vybavení včetně robotů si pořídíš znovu.

## Společná hra a ukládání

Závod 1 na 1 má oddělené pozice `Duel_v1` a `Duel_v1_recovery`. Obnovují se obě strany, peníze, batohy, parta, výcvik, výbava, náklady nosičů i kurýrů, rozpracovaná výroba, skóre a čas. Další připojený hráč přebírá uloženou západní stranu.

Běžné hostování používá `Hora_v1` a `Hora_v1_recovery`. Můžeš hrát sám. Pokud se připojí soupeř do rozehrané hry, otevře se protější strana bez čekání a bez smazání dosavadního náskoku. Další hráči posilují menší tým. V rámci týmu sdílíte finance a stroje. Po načtení se neprodaná hlína dočasných hostů vrátí na místo vykopání.

Hra střídá dva záznamy příslušného režimu a při pokračování vybere nejnovější platný. Původní pozice `Dul` zůstává oddělená.

Tahle větev obsahuje zdrojové soubory pro Unreal Engine 5.9. Starší vydané ZIPy novou horu neobsahují.

## Jak sestavit verzi s roboty pro Windows

1. Stáhni [ZIP větve codex/mountain-escape](https://github.com/TwendaCZ/kopeme-kamo/archive/refs/heads/codex/mountain-escape.zip) a rozbal ho do nové složky. Původní projekt nech zvlášť.
2. S nainstalovaným Unreal Engine 5.9 a nástroji pro vývoj her v C++ ve Visual Studiu klikni pravým na `KopemeKamo.uproject` a vyber **Generate Visual Studio project files**. Ve Windows 11 může být volba pod **Zobrazit další možnosti**.
3. Otevři vygenerované řešení ve Visual Studiu. Nastav **Development Editor** a **Win64** a sestav projekt KopemeKamo. Potom otevři `KopemeKamo.uproject` v Unreal Editoru.
4. V editoru vyber **Platforms → Windows**, nastav konfiguraci **Shipping** a klikni na **Package Project**. Jako cíl zvol novou prázdnou složku mimo projekt. [Postup podle Epic Games](https://dev.epicgames.com/documentation/unreal-engine/packaging-your-project?lang=en-US)
5. Zabal do ZIPu celou výslednou složku Windows včetně podsložek a souboru `steam_appid.txt`. Hra potřebuje i data vedle EXE.

## Pro vývoj

Otevřete `KopemeKamo.uproject` v Unreal Engine 5.9 (potřebuje Visual Studio s C++). Vše je v C++ ve složce `Source`, modely vznikají přímo v kódu. Zvuky a textury generuje `Tools/synth.py`, materiály a mapy `Tools/make_assets.py`. Zkoušku ve dvou spustí `Tools/test_coop.ps1`.

## Chceš hru upravit?

Klidně, může kdokoli. Hra je pod licencí MIT: smíš ji měnit, sdílet a udělat z ní vlastní verzi, jen u ní nech soubor `LICENSE`. Licence platí pro kód a soubory v tomhle repozitáři, samotný Unreal Engine má vlastní podmínky.

1. Nahoře klikni na **Fork**. Vznikne ti vlastní kopie, ve které můžeš měnit cokoli.
2. Uprav ji a ulož změny do své kopie.
3. Chceš úpravu dostat i sem? Klikni ve své kopii na **Contribute** a **Open pull request**.

Drobnosti jdou upravit i rovnou na webu: otevři soubor a klikni na tužku, kopii ti GitHub vytvoří sám. Nápady a chyby piš do **Issues**.
