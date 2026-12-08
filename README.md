# SolarClean IoT
Dashboard monitoring & kontrol pembersih panel surya otomatis (ESP32). Frontend mengikuti desain dark slate dari referensi, dengan backend Node.js tanpa paket tambahan dan firmware Arduino.

## Jalankan di Windows / VS Code
1. Instal Node.js 22 atau lebih baru dan Git. Ekstrak ZIP dan buka folder `solarclean-iot` (yang berisi `package.json`) di VS Code.
2. Buka Terminal > New Terminal dan jalankan `node -v`, lalu `npm start` (PowerShell jika npm diblokir: `npm.cmd start`). Tidak perlu `npm install`.
3. Buka http://localhost:3000. Default adalah simulator backend, bukan data sensor asli. Klik simulasi 18% lalu STOP, reset 0%, mode manual dan CLEAN NOW.
4. `npm test` menjalankan pengujian otomatis simulator dan REST API. `Ctrl+C` menghentikan server.

## Struktur
- `frontend/`: HTML, CSS, JS, simulator bersama, salinan firmware untuk modal.
- `backend/server.js`: HTTP server, REST API, proxy ke ESP32 dari konfigurasi lokal.
- `firmware/SolarClean/`: sketch dan contoh kredensial WiFi.
- `tests/`: tes Node.js; `.github/workflows/`: CI dan deploy demo Pages manual.

## ESP32 asli (jaringan lokal)
- Arduino IDE: board ESP32 Dev Module (ESP32 klasik dual-core), library ESP32Servo dan ArduinoJson versi 7; paket board ESP32 Arduino 3.x. Firmware belum dikompilasi/diuji pada perangkat fisik di lingkungan pembuatannya.
- Salin `firmware/SolarClean/secrets.example.h` menjadi `secrets.h`, lalu isi SSID dan password sendiri. Buka `SolarClean.ino`, pilih board & port, upload. Gunakan Serial Monitor 115200 untuk melihat IP. Kalibrasi awal sekitar 10 detik di udara bersih; mode awal perangkat manual agar aman. Aktifkan mode otomatis secara sengaja setelah pengujian.
- Salin `.env.example` menjadi `.env` di root. Isi `ESP32_URL=http://192.168.1.20` (ganti IP dengan hasil Serial Monitor, tanpa `/api/status`). PC dan ESP32 harus berada di jaringan lokal yang sama. Restart `npm start`. Dashboard akan menunjukkan ESP32 ONLINE jika telemetri berhasil; gagal koneksi tidak beralih diam-diam ke simulasi.
- Pin: LED debu 18, analog debu 34, ACS712 32, servo 13, relay 27. Verifikasi rangkaian sensor sesuai datasheet model GP2Y yang dipakai, khususnya polaritas pulsa, resistor/kapasitor, dan tegangan output. Jangan masukkan tegangan 5 V langsung ke ADC ESP32. ACS712 5 V memerlukan pengondisian tegangan yang benar, kalibrasi titik nol dan sensitivitas sesuai modul. Arus/daya sengaja tidak diisi hingga dikalibrasi; nilai ADC 4095 dapat menandakan saturasi. Gunakan suplai servo/pompa yang sesuai, proteksi beban induktif dan ground yang tepat. Uji tanpa pompa terlebih dahulu. Pastikan relay active-high benar; ubah RELAY_ON/OFF jika active-low. STOP adalah perintah software, bukan emergency stop fisik. Sediakan pemutus daya fisik.
- Konfigurasi awal mengikuti referensi: 100 sampel, threshold baseline + max(150, 6*sigma), batas high samples 5%. Sesuaikan hanya setelah pengujian; firmware menolak threshold tidak masuk rentang ADC dan sampel valid kurang dari 50. High samples adalah proporsi sampel valid di atas ambang, bukan kadar debu fisik. Nilai servo merupakan perintah posisi, bukan feedback. Manual clean maksimum 10 detik, auto maksimum 20 detik per aktivasi, lalu latch stop hingga kondisi bersih atau perintah baru; STOP mematikan relay dan servo kembali ke 0°. Tidak ada sistem penyimpanan permanen; grafik 40 titik, log 25 siklus.

## API backend
| Method | Endpoint | Data |
|---|---|---|
| GET | /api/health | status server dan sumber data |
| GET | /api/status | telemetri + source |
| POST | /api/command | `{"action":"CLEAN_NOW"}`, `{"action":"STOP"}`, `{"action":"CALIBRATE"}`, `{"autoMode":true}` atau false |
| POST | /api/simulation | `{"highPercent":18}` (simulasi saja) |

## Upload ke GitHub
Buat repo kosong `solarclean-iot` di https://github.com/new (jangan centang README, .gitignore atau license otomatis jika mengikuti langkah Git berikut). Di terminal root folder:
```bash
git init
git add .
git commit -m "Initial SolarClean IoT project"
git branch -M main
git remote add origin https://github.com/USERNAME/solarclean-iot.git
git push -u origin main
```
Ganti USERNAME, login Git jika diminta. Jika nama/email Git belum diset, gunakan `git config --global user.name "Nama Anda"` dan `git config --global user.email "email Anda"`. Jangan commit `.env` atau `secrets.h`. Tidak perlu upload ZIP; upload isi folder proyek.

## Publikasi demo GitHub Pages (opsional)
Settings > Pages > Source: GitHub Actions. Actions > Deploy demo to GitHub Pages > Run workflow. Demo statis berjalan dengan simulator browser, bukan ESP32 asli. GitHub Pages tidak menjalankan backend Node.js dan HTTPS publik tidak cocok mengakses HTTP lokal ESP32 secara langsung. Untuk kontrol asli gunakan backend lokal. Backend bind localhost secara default; jangan expose ke internet atau jaringan tidak tepercaya: belum ada autentikasi pengguna, TLS, atau proteksi akses fisik. Deployment publik yang mengontrol alat membutuhkan autentikasi, HTTPS, akses jaringan aman, dan otorisasi perangkat. Tailwind, Chart.js dan font memakai CDN, jadi internet dibutuhkan untuk tampilan lengkap dan grafik.
