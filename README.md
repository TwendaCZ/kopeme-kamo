# KOPEME, KÁMO!

Kopací hra pro dva v Unreal Engine 5.9. Dole kopete rudu a řešíte závaly, nahoře na dvorku ji pásy, drtič a pec mění na peníze.

## Jak si zahrát

Unreal nepotřebujete.

1. V části **Releases** stáhněte `KOPEME-KAMO.zip`, celý ho rozbalte a spusťte `KopemeKamo.exe`.
2. Oba zapněte Steam a přihlaste se, každý na svůj účet. Hru ve Steamu mít nemusíte, slouží jen ke spojení.
3. Jeden klikne na **Hostovat novou hru** a pošle druhému kód z menu.
4. Druhý kód zadá a klikne na **Připojit**.

Oba musíte mít stejnou verzi hry. Je jen pro Windows a není podepsaná, takže Windows může při spuštění varovat.

## Ovládání

| Klávesa | Co dělá |
|---|---|
| WASD, mezerník | pohyb, skok |
| Levé tlačítko | kopat / postavit |
| Pravé tlačítko | hodit kousek z krosny |
| E | použít, chytit, vložit |
| Q | čmuchadlo (ve výtahu nahoru) |
| Kolečko nebo 1–8 | výběr věci |
| R / X | otočit / sbalit stroj |
| G | zařvat na kámoše |

## Pro vývoj

Otevřete `KopemeKamo.uproject` v Unreal Engine 5.9 (potřebuje Visual Studio s C++). Vše je v C++ ve složce `Source`, modely vznikají přímo v kódu. Zvuky a textury generuje `Tools/synth.py`, materiály a mapy `Tools/make_assets.py`. Zkoušku ve dvou spustí `Tools/test_coop.ps1`.

## Chceš hru upravit?

Klidně, může kdokoli. Hra je pod licencí MIT: smíš ji měnit, sdílet a udělat z ní vlastní verzi, jen u ní nech soubor `LICENSE`. Licence platí pro kód a soubory v tomhle repozitáři, samotný Unreal Engine má vlastní podmínky.

1. Nahoře klikni na **Fork**. Vznikne ti vlastní kopie, ve které můžeš měnit cokoli.
2. Uprav ji a ulož změny do své kopie.
3. Chceš úpravu dostat i sem? Klikni ve své kopii na **Contribute** a **Open pull request**.

Drobnosti jdou upravit i rovnou na webu: otevři soubor a klikni na tužku, kopii ti GitHub vytvoří sám. Nápady a chyby piš do **Issues**.
