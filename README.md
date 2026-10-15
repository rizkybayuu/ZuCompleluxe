# ZuCompleluxe (v0.3.0)

> **Version:** 0.3.0 (Multi-Path & Multi-Skull Stability Milestone)  
> **Target Game:** *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap)  
> **Project Scope:** Core Engine Framework for the upcoming **Zuma Compleluxe** Total Conversion Mod  
> **Changelog:** [CHANGELOG.md](CHANGELOG.md)

**ZuCompleluxe** adalah framework modifikasi biner (*binary modding framework*) dan reverse-engineering tingkat rendah untuk *Zuma Deluxe* (v1.0.0.1). Framework ini dirancang untuk memodernisasi engine asli PopCap Games era 2003 secara non-invasif: menyuntikkan kapabilitas multi-jalur, visual multi-skull, 11 warna bola dinamis, dan animasi WebP tanpa memerlukan dekompilasi ulang ilegal maupun modifikasi file game proprietary lainnya.

Framework ini merupakan fondasi engine (**v0.3.0**) yang dikembangkan khusus untuk mewujudkan total conversion mod: **Zuma Compleluxe**.

---

## 🧭 Filosofi & Inti Awal Proyek (Core Concept & Philosophy)

Sejak awal pengembangannya, proyek ini dibangun di atas dua prinsip rekayasa balik yang sangat tegas:

### 1. Patch Eksklusif pada `Zuma.exe` (Untouched Vanilla Ecosystem)
Modifikasi engine game sering kali terjebak dalam pembongkaran menyeluruh atau penggantian file dependensi komersial. ZuCompleluxe mengambil pendekatan bedah ortogonal:
- **Hanya `Zuma.exe` yang Dipatch**: Seluruh modifikasi kode game dan penambahan fitur dipusatkan 100% ke dalam eksekutable `Zuma.exe` melalui penambahan section PE resmi (`.zdata`, `.zcol`, `.anim`, `.zep`, `.zep2`) dan pemanggilan sidecar DLL baru.
- **Ekosistem Pendukung Dibiarkan Vanilla**: Komponen komersial retail seperti `zumares.dll` (wrapper DRM GameHouse / decoding entry point) dan `bass.dll` (audio engine Un4seen) dibiarkan 100% murni vanilla, tidak dipatch, tidak dibungkus (*wrapper*), dan tidak didistribusikan ulang. Mod bekerja dengan beradaptasi terhadap ekosistem yang sudah ada.

### 2. Penggantian Nilai Atribut Unik Semantik Alih-Alih Alamat Kaku (AOB Signature Scanning)
Patcher modifikasi generasi lama umumnya menggunakan alamat virtual memori yang di-*hardcode* (`0x00418B15`, `0x00406B20`, dsb.). Pendekatan alamat kaku ini sangat rapuh: bila ada build berbeda, pergeseran section, atau distribusi game lain (misal Steam vs CD vs GameHouse), patcher langsung rusak atau merusak biner.

ZuCompleluxe mengganti paradigma tersebut dengan **Dynamic AOB (Array of Bytes) & Capstone Structural Scanning**:
- **Pencocokan Pola Semantik**: Patcher memindai biner `.text` menggunakan tanda tangan instruksi unik (seperti pola alokasi `push 0x12C`, sequence register swap, displacement struct unik `[esi + 0x5C]`, dan opcode pembagi warna), bukan alamat memori statis.
- **Penggantian Nilai Atribut Unik**: Setelah lokasi unik ditemukan melalui sidik jari semantiknya, patcher hanya mengganti nilai atribut kritis secara presisi:
  - Nilai alokasi: `push 0x12C` (300 byte) diganti menjadi `push 0x308` (776 byte).
  - Batas loop konstruktor vektor: `push 3` (`6A 03`) diganti menjadi `push 10` (`6A 0A`).
  - Pembagi warna katak: divisor `6` diganti menjadi `11`.
  - Sentinel status XML: default `mNumColors` diubah menjadi `0` untuk membedakan deklarasi warna eksplisit.
  - Alih alur loop: Relokasi array kurva aktif/staging dari buffer struct tetap ke array pointer heap dinamis.
- **Penyaluran Konfigurasi Runtime Dinamis (`.zdata`)**: RVA fungsi penting engine (`Curve::Curve`, `CurveDesc`, `std::string::assign`, `Curve::Init`, `op_new`, dsb.) dan kapasitas `max_holes` di-resolve saat build dan disuntikkan ke tabel data `ZEP_EngineConfig` v2 di `.zdata`. Kode C sidecar membaca tabel ini saat runtime tanpa memiliki satupun alamat mesin yang di-hardcode.

---

## 🐛 Riwayat Bug Kritis pada v0.2.0 dan Solusinya di v0.3.0

Pada rilis **v0.2.0**, engine berhasil menjalankan 11 warna bola dan pengujian dasar kurva ekstra. Namun, ketika level multi-kurva kompleks (seperti `spiral` dengan 10 kurva) dimainkan secara penuh di bawah pengawasan ketat *PageHeap* (debugger diagnosis memori), serangkaian bug tersembunyi yang diwarisi dari arsitektur engine PopCap 2003 terungkap dan berhasil dituntaskan pada **v0.3.0**:

### 1. Crash Use-After-Free / Out-of-Bounds `Ball::mNearestWaypoint` (Access Violation @ `0x00401D46`)
- **Penyebab (v0.2.0)**: Di dalam engine vanilla, struct `Ball` memiliki array tetap berukuran 3 elemen: `mNearestWaypoint[3]` pada offset `+0x9C`, `+0xA0`, dan `+0xA4` (total alokasi chunk `Ball` adalah `0xA8` / 168 byte). Ketika level memiliki 4 kurva atau lebih, fungsi setter (`0x00401D20`) dan getter (`0x00401D40`) menggunakan indeks kurva `EAX >= 3`, sehingga mengakses memori `+0xA8` ke atas. Operasi ini menimpa heap chunk tetangga (*wild write*), memicu crash di `Gun::Draw` atau `RtlFreeHeap`, dan melempar PageHeap fault instan di `0x00401D46`.
- **Solusi (v0.3.0)**: Memetakan ulang pemanggilan `Ball::SetWayPoint` dan `Ball::GetWayPoint` di `.text` ke implementasi dinamis di sidecar DLL dengan buffer yang aman.

### 2. Crash Latent Overread Koin `TreasurePoint` (`FUN_00413BA0` @ `0x00413D0B` / `0x00413D48`)
- **Penyebab (v0.2.0)**: Node `TreasurePoint` (titik koin harta) hanya mengalokasikan 28 byte memori (`push 0x1C`), yang hanya menyediakan array jarak untuk 3 kurva (`dist[3]` pada offset `node+0x10..+0x1B`). Namun, loop pemrosesan koin di `FUN_00413BA0` melakukan perulangan sebanyak `mNumCurves` (10 kurva). Pada iterasi kurva ke-5 (`EDI=4`), instruksi membaca `node+0x20` yang langsung menabrak *guard page* PageHeap (`0x2BA2B000`) dan crash Access Violation.
- **Solusi (v0.3.0)**: Memasang *guard clamp* `min(mNumCurves, 3)` melalui code cave murni RX di section `.zep2` (`STAGE2_TREASURE_CLAMP_A` dan `CLAMP_B`), menjaga agar pembacaan node jarak koin tidak pernah melampaui 3 kurva.

### 3. Heap Corruption Latent Loop `DescReset` (`FUN_00421A10` @ `0x00421BF7` / `0x00421C61`)
- **Penyebab (v0.2.0)**: Loop reset deskriptor kurva menulis ke `LevelDesc + i * 0x7C` sebanyak `mNumCurves` kali. Struktur `LevelDesc` vanilla hanya dialokasikan sebesar `0x220` byte (hanya muat 3 record kurva @ 0x7C byte). Jika level memiliki kurva $\ge 4$, loop menulis melewati batas heap chunk `LevelDesc`.
- **Solusi (v0.3.0)**: Memasang clamp semantik `min(mNumCurves, 3)` pada register `ECX` dan `EAX` di `.zep2` (`STAGE2_DESCRESET_CLAMP_A` dan `CLAMP_B`), mencegah penulisan liar ke buffer `LevelDesc`.

### 4. Bug Visual: Tengkorak Path 9 & 10 Hilang dan Persebaran Skull Kacau
- **Penyebab (v0.2.0)**: Fungsi `ZEP_AddHole` pada sidecar DLL memiliki pengecekan hardcoded `if (num_holes < 3)`. Begitu engine membuat 3 lubang skull, pembuatan lubang baru langsung ditolak dan kurva 4..10 dipaksa memakai `hole 0`. Akibatnya, pada level 10-kurva seperti `spiral` (di mana koordinat akhir Path 9 dan Path 10 berjarak > 89 pixel dari lubang lainnya dan membutuhkan lubang fisik sendiri), tengkorak untuk Path 9 dan 10 **tidak pernah dirender** sama sekali dan persebaran tengkorak menjadi berantakan. Selain itu, pengecekan `h >= 3` di `ZEP_SetHolePercent` memotong animasi mulut terbuka untuk lubang ke-4 dan seterusnya.
- **Solusi (v0.3.0)**: Menyalurkan field dinamis `max_holes` (10) melalui konfigurasi `ZEP_EngineConfig` v2. Membuka kapasitas `ZEP_AddHole`, `ZEP_SetHolePercent`, dan `ZEP_SetHoleSomething` hingga 10 lubang penuh, menyajikan tengkorak dan animasi mulut membuka untuk seluruh 10 jalur secara akurat.

### 5. Ketergantungan Alamat Hardcoded pada Sidecar
- **Penyebab (v0.2.0)**: Sidecar DLL masih memuat pemanggilan ke alamat absolut engine (misal `0x00414290`, `0x00406B20`, `0x004D1915`).
- **Solusi (v0.3.0)**: Dirombak total menjadi arsitektur konfigurasi dinamis. Patcher menulis seluruh RVA hasil resolve ke `.zdata` (+0x400), dan DLL mengonsumsinya secara dinamis saat proses attaching (`DllMain`).

---

## 🌟 Fitur Utama & Pencapaian Arsitektur v0.3.0

1. **Arsitektur Multi-Curve Penuh (Hingga 10 Jalur Simultan)**:
   - Dukungan penuh `curve4` hingga `curve10` di `levels.xml`.
   - 19 loop kritis engine (pergerakan bola, tubrukan, rendering, swap kurva) dialihkan ke array pointer heap dinamis.
   - Bersertifikasi bersih di bawah Windows PageHeap (`gflags /p /enable Zuma.exe /full`).
2. **Sub-Sistem Multi-Skull Dinamis (10 Lubang Fisik & Animasi Mulut)**:
   - Alokasi buffer `HoleMgr` `0x308` byte menampung 10 objek `Hole` fisik secara native.
   - Rendering presisi untuk semua endpoint jalur terpisah (> 89 px) dan penggabungan animasi mulut cerdas (`max` percentage) untuk jalur yang berbagi lubang.
3. **Penyaluran Konfigurasi Runtime Dinamis (`ZEP_EngineConfig` v2)**:
   - Header konfigurasi 52-byte di section `.zdata` yang menyalurkan seluruh RVA engine dan kapasitas `max_holes=10`.
   - Dilengkapi *fail-safe fallback*: bila konfigurasi tidak valid, DLL otomatis kembali ke mode vanilla yang aman tanpa crash.
4. **Dynamic AOB & Capstone Structural Signature Scanning (`site_resolver.py`)**:
   - 59 situs engine (38 Stage 1, 15 Stage 2, 4 Config symbols, 1 reference count, 1 count function) ditemukan otomatis via signature AOB dan inspeksi operan Capstone x86.
5. **Acceptance Test Suite 5-Gate (`test_aob_scan.py`)**:
   - Memvalidasi integritas biner secara ketat: hash kriptografis SHA-256, asersi nominal VA 1:1, uji penolakan biner rusak, dan audit diff byte-per-byte yang membuktikan **263 byte modified di `.text` dan tepat 0 byte tak bertuan (0 unowned diffs)**.
6. **Sistem 11 Warna Bola Penuh (`zumaextracolor.dll`)**:
   - Progresi dinamis Adventure (skala 4 s.d. 11 warna) dan Gauntlet (Rabbit s.d. Sun God).
   - Trampoline murni RX pada section `.zcol` tanpa flag RWX.
7. **Animasi WebP Backgrounds & Sprites (`zumawebp.dll`)**:
   - Streaming animasi multi-frame `bg.webp` dan sprite resolusi tinggi tanpa membongkar `.pak`.
8. **Distribusi Bersih 4-File Mod**:
   - Hanya menghasilkan: `Zuma.exe`, `zumaextrapath.dll`, `zumaextracolor.dll`, dan `zumawebp.dll`.

---

## 📁 Struktur Repositori

```
ZuCompleluxe/
├── .builder/                     # Patcher PE byte-level dan generator code cave
│   ├── site_resolver.py          # Dynamic AOB & Capstone structural site resolver (59 sites)
│   ├── patch_imports.py          # Injektor IAT & konfigurasi ZEP_EngineConfig v2 ke .zdata
│   ├── patch_extracolor.py       # Patcher 11 warna bola (.zcol RX trampoline & palet)
│   ├── patch_anim_hook.py        # Hook runtime render animasi WebP (.anim cave)
│   ├── patch_extrapath.py        # Stage 1: Ekspansi heap array kurva Board (.zep cave)
│   ├── patch_extrapath_stage2.py # Stage 2: Hook runtime kurva 4..10 & loop clamps (.zep2 cave)
│   ├── test_aob_scan.py          # Test suite 5-gate acceptance test & byte diff audit
│   ├── pe_util.py                # Parser PE murni Python dan manipulator section
│   └── verify_pe.py              # Auditor keamanan section PE dan integritas impor
├── docs/                         # Catatan audit reverse-engineering dan layout memori
├── src/                          # Kode sumber C untuk sidecar DLL
│   ├── zumaextrapath.dll.c       # Implementasi sidecar kurva dinamis & proksi HoleMgr
│   ├── zumaextracolor.dll.c      # Implementasi sidecar 11-warna bola & tree walker
│   ├── zumawebp.dll.c            # Renderer WebP terintegrasi PopCap
│   └── zumawebp_player.c / .h    # Demuxer libwebp dan pewaktu frame
├── base/                         # Folder biner retail Zuma.exe asli (diabaikan git)
├── binary/                       # Folder output biner mod terkompilasi (diabaikan git)
├── build.bat                     # Script 1-Click Master Builder terpadu
├── LICENSE.md                    # Lisensi MIT & catatan legal
├── CHANGELOG.md                  # Riwayat versi dan perubahan
└── README.md                     # Dokumentasi utama proyek
```

---

## 🛠️ Panduan Build 1-Klik (`build.bat`)

### Prasyarat
1. **Sistem Operasi**: Windows 7 / 8 / 10 / 11 (32-bit atau 64-bit).
2. **Eksekutable Game Asli**: Salinan legal retail *Zuma Deluxe* v1.0.0.1 (GameHouse / PopCap):
   - Ukuran: `1,292,157` bytes
   - MD5: `54228cda040897265f6dc9e9f9cf2b29`
   - SHA-256: `ec3aaf01a887b8f6093aef7ff7c20d8612f86ebecaabbc35ac18b0d1977eb00d`
3. **Toolchain Kompilator C & Python (Otomatis)**:
   - Didukung: MinGW-w64 (GCC), MSVC, Zig (`zig cc`), atau Clang. Jika belum terpasang, script otomatis mengunduh toolchain portabel.
   - Python 3.8+ dengan library standar (`struct`, `hashlib`, `os`, `sys`, `pefile`, `capstone`).

### Eksekusi Build
Letakkan `Zuma.exe` retail asli ke dalam folder `base/Zuma.exe`, lalu jalankan:

```cmd
build.bat
```
*(Gunakan `build.bat -y` untuk mode non-interaktif/otomatis)*.

Setelah proses build selesai, salin 4 file dari folder `binary\` (`Zuma.exe`, `zumaextrapath.dll`, `zumaextracolor.dll`, `zumawebp.dll`) ke folder instalasi game Zuma Deluxe Anda.

---

## 📐 Detail Teknis Arsitektur Memori

### Layout `HoleMgr` (`0x308` bytes, Alokasi Dinamis)
```
+0x000: vtable pointer (0x004FE734)
+0x074: int mNumHoles               (Jumlah hole aktif)
+0x078: int mCurveToHole[3]         (Pemetaan kurva vanilla 0..2)
+0x084: Hole mHoles[10]             (10 slot objek Hole @ 0x38 bytes, rentang +0x084 s.d. +0x2B4)
        ├─ +0x00: id / flags
        ├─ +0x0C: float x
        ├─ +0x10: float y
        ├─ +0x14: int mFrame        (Frame animasi tengkorak, dibaca DrawSingleHole)
        ├─ +0x18: int mTimer        (0 pembaca di engine)
        ├─ +0x1C: float mRotation   (Rotasi derajat tengkorak)
        ├─ +0x20: float mPercent[3] (Persentase pendekatan kurva vanilla)
        └─ +0x2C: int mSomething[3] (Buffer pembantu nilai)
+0x2B4..+0x308: Buffer padding aman (84 byte headroom)
```

### Layout `ZEP_EngineConfig` v2 (`.zdata` @ `+0x400`, 52 bytes)
```
[Offset] Tipe      Field                  Deskripsi
+0x00    uint32_t  magic                  0x4350455A ("ZEPC")
+0x04    uint32_t  version                2 (Struktur v2)
+0x08    uint32_t  struct_size            52 (0x34 bytes)
+0x0C    uint32_t  rva_curve_ctor         RVA Curve::Curve (0x00414290)
+0x10    uint32_t  rva_curvedesc_ctor     RVA CurveDesc::CurveDesc (0x00406B20)
+0x14    uint32_t  rva_str_assign         RVA std::string::assign (0x00409B00)
+0x18    uint32_t  rva_curve_init         RVA Curve::Init (0x004173E0)
+0x1C    uint32_t  rva_op_new             RVA operator new (0x004D1915)
+0x20    uint32_t  rva_add_hole           RVA HoleMgr::AddHole (0x00402860)
+0x24    uint32_t  rva_set_percent        RVA HoleMgr::SetHolePercent (0x00402790)
+0x28    uint32_t  rva_set_something      RVA HoleMgr::SetHoleSomething (0x00402810)
+0x2C    uint32_t  sizeof_curve           Ukuran struct Curve (0x84 bytes)
+0x30    uint32_t  max_holes              Kapasitas maksimum HoleMgr (10)
```

---

## 📜 Lisensi & Ketentuan Hukum (License & Disclaimer)

- **Merek Dagang & Hak Cipta**: *Zuma* dan *Zuma Deluxe* adalah merek dagang dan hak cipta terdaftar milik **PopCap Games, Inc.** / **Electronic Arts Inc.**. Biner retail dasar yang dianalisis berasal dari distribusi **GameHouse, Inc.**.
- **Tujuan Edukasi & Interoperabilitas**: Proyek ini merupakan riset rekayasa balik perangkat lunak independen untuk pelestarian digital dan peningkatan interoperabilitas sistem modern di bawah pengecualian hukum yang berlaku (17 U.S.C. § 1201(f)).
- **Tanpa Distribusi Aset Proprietary**: Repositori ini tidak memuat dan tidak mendistribusikan arsip game berhak cipta (`.pak`, audio, tekstur, atau eksekutable asli). Pengguna wajib memiliki salinan legal retail *Zuma Deluxe* untuk menerapkan modifikasi ini.
- **Lisensi Kode**: Seluruh kode sumber baru, skrip `.builder/`, dan sidecar DLL dilisensikan di bawah [MIT License](LICENSE.md).
