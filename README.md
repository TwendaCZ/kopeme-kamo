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
| N za východem | Začít další horu, pouze hostitel |
| Esc | Nabídka a odchod |

## Společná hra a ukládání

Hraj sám nebo pošli spoluhráči kód z nabídky přes Steam. Oba potřebujete stejnou sestavenou verzi. Peníze, vylepšení a postup sdílíte, batoh má každý vlastní. Hostitel ukládá do samostatné pozice Hora_v1. Po načtení se neprodaná hlína vrátí na místo vykopání. Původní pozice Dul zůstává oddělená.

Tahle větev obsahuje zdrojové soubory pro Unreal Engine 5.9. Starší vydané ZIPy novou horu neobsahují.

## Pro vývoj

Otevřete `KopemeKamo.uproject` v Unreal Engine 5.9 (potřebuje Visual Studio s C++). Vše je v C++ ve složce `Source`, modely vznikají přímo v kódu. Zvuky a textury generuje `Tools/synth.py`, materiály a mapy `Tools/make_assets.py`. Zkoušku ve dvou spustí `Tools/test_coop.ps1`.

## Chceš hru upravit?

Klidně, může kdokoli. Hra je pod licencí MIT: smíš ji měnit, sdílet a udělat z ní vlastní verzi, jen u ní nech soubor `LICENSE`. Licence platí pro kód a soubory v tomhle repozitáři, samotný Unreal Engine má vlastní podmínky.

1. Nahoře klikni na **Fork**. Vznikne ti vlastní kopie, ve které můžeš měnit cokoli.
2. Uprav ji a ulož změny do své kopie.
3. Chceš úpravu dostat i sem? Klikni ve své kopii na **Contribute** a **Open pull request**.

Drobnosti jdou upravit i rovnou na webu: otevři soubor a klikni na tužku, kopii ti GitHub vytvoří sám. Nápady a chyby piš do **Issues**.
