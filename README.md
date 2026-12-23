# KOPEME, KÁMO! • Cesta z hory

Jsi uprostřed hory. V ruce máš lžičku. První záběr tě posune o 0,000000001 % blíž k dennímu světlu. Kopej před sebe, po jedné sbírej hroudy a po modrých šipkách je odnes k výkupu.

## První výprava

1. Spusť novou hru. Kopej do hnědé stěny před sebou levým tlačítkem myši.
2. U každé hroudy stiskni E. Do prvního batohu se vejdou čtyři.
3. Otoč se a po kolejích dojdi k tyrkysovému pultu. Klávesou E prodej celý batoh.
4. Za první 4 Kč si klávesou 1 kup krumpáč. Další vylepšení postupně zdražují.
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
| T, potom 1–6 | Otevřít talenty a utratit bod pro celou partu |
| N za východem | Začít další horu, pouze hostitel |
| Esc | Nabídka a odchod |

## Roboti a talenty

První čtyři ručně vykopané a prodané hroudy dají 16 XP a první bod talentu. Za vlastní záběr dostaneš 1 XP a za každou ručně prodanou hroudu další 3 XP. Každá hrouda prodaná vozíkem přidá 1 XP. Při odkrytí každé ze sedmi minerálních žil získá parta jednorázovou odměnu.

Za 96 Kč si můžeš pořídit vozík. Sbírá volné hroudy a odváží je k pultu, takže můžeš zůstat u stěny. Za 160 Kč pořídíš vrtacího robota. Kope po tvém boku a nechává hlínu na zemi. Když se podlaha zaplní, počká, až se uvolní místo. Oba stroje mají deset stupňů a pracují jen v běžící hře.

Talenty mají tři větve. V každé odemkneš druhou dovednost po třech bodech v první.

- **Kopání** přidává sílu a rychlost ručního kopání.
- **Přeprava** zvětšuje batoh a zrychluje chůzi.
- **Automatizace** zvyšuje výkon vrtacího robota a kapacitu vozíku.

Do další hory si přeneseš úroveň, XP, volné body a všechny talenty. Vybavení včetně robotů si pořídíš znovu.

## Společná hra a ukládání

Hraj sám nebo pošli spoluhráči kód z nabídky přes Steam. Oba potřebujete stejnou sestavenou verzi. Peníze, vylepšení a postup sdílíte, batoh má každý vlastní. Hostitel ukládá do samostatné pozice Hora_v1. Po načtení se neprodaná hlína vrátí na místo vykopání. Původní pozice Dul zůstává oddělená.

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
