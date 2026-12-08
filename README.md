# Käyttöjärjestelmät ja systeemiohjelmointi – harjoitustyöt

Ratkaisut kurssin miniprojekteihin (pohjana OSTEP-kirjan projektit,
https://github.com/remzi-arpacidusseau/ostep-projects).

| Kansio | Projekti | Ohjelmat |
|---|---|---|
| `project1-reverse/` | Project 1: Warmup to C and Unix programming | `reverse` |
| `project2-unix-utilities/` | Project 2: Unix Utilities | `my-cat`, `my-grep`, `my-zip`, `my-unzip` |
| `project5-pzip/` | Project 5: Parallel Zip | `pzip`, `punzip` |

## Kääntäminen

Vaatii Linuxin, `gcc`:n ja `make`:n. Jokainen kansio kääntyy omalla Makefilellään
(`-Wall -Werror -Wextra`):

```sh
make -C project1-reverse
make -C project2-unix-utilities
make -C project5-pzip
```

## Käyttö

```sh
./reverse [input] [output]
./my-cat file ...
./my-grep searchterm [file ...]
./my-zip file ... > out.z
./my-unzip out.z ...
./pzip file ... > out.z
./punzip out.z ...
```

Tarkempi kuvaus toteutuksesta on kunkin lähdekooditiedoston alussa olevassa kommentissa.
