# KOPEME, KÁMO! Továrna 1 na 1

Závod pro dva hráče. Oba začínáte v malé jeskyni uvnitř stejné hory. Kopete, stavíte továrnu, řídíte roboty a obchodujete spolu. Kdo první prorazí všech 7 vrstev, je venku a vyhrál.

## Zahrát si

1. Stáhni [KOPEME-KAMO-TOVARNA-11.zip](https://github.com/TwendaCZ/kopeme-kamo/releases/tag/tovarna-11), celý ho rozbal a spusť `KopemeKamo.exe`. Jen pro Windows. Oba potřebujete stejnou verzi.
2. Oba zapněte Steam, každý na svém účtu. Hru na Steamu mít nemusíte.
3. Jeden klikne na **TOVÁRNA 1 na 1** a pošle druhému kód. Druhý ho zadá a dá **Připojit**.

Hra není podepsaná, takže Windows může při spuštění varovat. Samotnou továrnu si můžeš projít i přes **Zkusit továrnu sám**.

## Jak se hraje

- Na začátku kopeš ručně a nosíš rudu k výkupu. Potom stavíš vrtáky, pásy, pece a montáže.
- Skálu kolem si prokopeš, kam chceš: ručně, razicím robotem nebo náloží.
- Každá vrstva chce jiné zboží, takže továrnu pořád předěláváš.
- Oba máte stejnou horu, stejné zakázky i pravidla. Každá hora má ale dvě jiné vlastnosti a jiné vrstvy.
- Po každé vrstvě kromě poslední si vybereš jednu ze tří karet.

| Klávesa | Akce |
|---|---|
| WASD, mezerník | Pohyb a skok |
| Levé tlačítko | Kopat nebo stavět, pás se táhne myší |
| 1 až 9 | Vybrat stavbu |
| R nebo kolečko | Otočit |
| Pravé tlačítko nebo X | Zbourat |
| E | Prodat, vložit, nastavit stroj, opravit, odstřelit skálu |
| Tab / M / K | Přehled / hora / karty |
| B / T / I | Roboti / obchod / sklad a batoh |
| F | Sonda |
| Esc | Pauza a kód |

## Pro vývoj

Potřebuješ Unreal Engine 5.9 a Visual Studio s C++. Otevři `KopemeKamo.uproject`. Pravidla továrny jsou v `Source/KopemeKamo/Factory.cpp`, návrh a stav v [NAVRH.md](NAVRH.md).

- `Tools/test_factory.ps1` zkouší pravidla továrny.
- `Tools/sim_race.ps1` nechá počítačové hráče projít celé závody.

## Licence

MIT, viz [LICENSE](LICENSE). Hru můžeš upravovat a sdílet. Unreal Engine má vlastní podmínky.
