# fsutil — fayl tizimi utilitasi (C)

**F.I.Sh:** Nasrullayev Sunnatillo
**Guruh:** SRM002-2
**Fan:** Operatsion tizimlar — 4-topshiriq
**Mavzu:** Fayl tizimi: katalogni rekursiv aylanish va fayl nusxalash utilitasi

## Qisqa tavsif

`fsutil` — POSIX tizim chaqiruvlariga (`opendir`, `readdir`, `scandir`, `lstat`, `open`, `read`, `write`, `mkdir`, `readlink`, `symlink`, `chmod`) asoslangan, bitta fayldan iborat konsol dasturi. Katalog daraxtini rekursiv aylanib o'tadi va to'rtta buyruqni bajaradi:

| Buyruq | Vazifasi |
|---|---|
| `tree [katalog]` | Katalog daraxtini chizadi, fayl hajmi va symlink nishonini ko'rsatadi |
| `du [yo'l]` | Har bir katalogning umumiy hajmini hisoblaydi |
| `find <katalog> <nom>` | Nomida berilgan matn bo'lgan fayl va kataloglarni qidiradi |
| `copy <manba> <maqsad>` | Faylni yoki katalogni butun ichidagilari bilan nusxalaydi |

## Xususiyatlari

- Rekursiya orqali ixtiyoriy chuqurlikdagi kataloglarni aylanadi
- Symlink'lar `lstat` bilan aniqlanadi va ergashilmaydi (cheksiz sikl bo'lmaydi); nusxalashda symlink sifatida saqlanadi
- Fayl ruxsatlari (`chmod`) nusxalanadi
- Fayl 64 KB bo'laklab o'qib-yoziladi, shuning uchun katta fayllar xotirani to'ldirmaydi
- Katalogni o'zining ichiga nusxalashda cheksiz rekursiyadan himoya bor (`st_dev` + `st_ino` solishtiriladi)
- Maqsad yo'l mavjud bo'lsa, mavjud ma'lumotlar ustiga yozilmaydi

## Qanday ishga tushiriladi

```bash
make
./fsutil tree .
./fsutil du ~/Documents
./fsutil find /etc conf
./fsutil copy ./manba ./nusxa
```

Qo'lda kompilyatsiya:

```bash
gcc -Wall -Wextra -std=c11 -O2 main.c -o fsutil
```

Tozalash: `make clean`. Tezkor sinov: `make test`.

## Namuna

```
$ ./fsutil tree demo
demo
├── a/
│   ├── b/
│   │   └── f.txt (3 B)
│   └── y.c (3 B)
├── lnk -> x.c
└── x.c (3 B)

2 ta katalog, 4 ta fayl
```

## Fayllar

- `main.c` — dastur kodi
- `Makefile` — kompilyatsiya qoidalari
- `README.md` — shu hujjat

## Talablar

Linux yoki macOS, `gcc`, `make`.






