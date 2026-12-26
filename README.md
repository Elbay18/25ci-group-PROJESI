# İşletim Sistemleri Projesi: Üretici-Tüketici ve Kilitlenme (Deadlock) Tespiti

Sakarya Üniversitesi - Bilgisayar Mühendisliği, 2026-2027 Güz İşletim Sistemleri Dersi.
C dili ve POSIX iş parçacıkları (pthread) ile yazılmış çok iş parçacıklı üretici-tüketici
simülatörü; wait-for graph tabanlı kilitlenme tespiti ve performans ölçümü içerir.

## Grup 25 - Üyeler
- Farhad Ramazanov - b231210568
- Kanan Mammadov - b231210569
- Elbay Mammadov - b241210565

## Gereksinimler
Linux veya WSL (Ubuntu), `gcc`, `make`. Windows'ta doğrudan çalışmaz (pthread/POSIX).

## Derleme ve çalıştırma
    make                      # simulator dosyasını üretir
    make test                 # birim testleri
    ./simulator configs/ornek.txt
    ./simulator -v configs/deney1.txt          # kilit/bekleme olaylarını ekrana da yazar
    ./simulator -o docs/results.csv configs/deney1.txt   # sonucu CSV dosyasına ekler
    bash run_experiments.sh   # 5 deneyi (her biri 60 sn) çalıştırır
    make clean

Çalışma sırasında tüm olaylar `simulator.log` dosyasına yazılır.

## Yapılandırma dosyası biçimi
    A[22]      // A tamponunun boyutu (B[12] de aynı biçimde)
    t:20       // çalışma süresi (sn)
    P1>A       // P1 üreticisi A bileşenini üretir
    A>C1       // C1 tüketicisi A bileşenini tüketir
    B>C3>A     // C3 B'yi tüketir ve A üretir
    P1:2       // P1 her 2 ms'de bir üretir
    C1:2       // C1 tüketimi 2 ms sürer (süresi yazılmazsa 10 ms)
    deadlock:1 // (isteğe bağlı) zincirleme tüketiciler iki tamponu iç içe kilitler,
               // kilitlenmeyi yapay olarak oluşturur (Deney 3)

## Dizin yapısı
    Makefile  README.md  run_experiments.sh
    src/      main.c config.c buffer.c producer.c consumer.c deadlock.c logger.c metrics.c
              common/utils.c utils.h
    configs/  örnek ve deney yapılandırmaları (deney1..5)
    tests/    birim testleri ve hatalı yapılandırma örnekleri
    docs/     REPORT.pdf, results.csv, terminal_ciktisi.txt
Kilitlenmeyi görmek için (Deney 3):

./simulator configs/deney3.txt
grep DEADLOCK simulator.log

Çıktıda döngüsel bekleme, bloke iş parçacıkları, kaynak çekişmesi ve seçilen kurban görünür. Deney 3’te kilitlenmeyi yapay olarak oluşturan deadlock:1 seçeneği açıktır; diğer deneylerde kapalıdır.
## Tasarım özeti
- **Tampon:** dairesel dizi, 1 mutex + 2 koşul değişkeni (`not_full`, `not_empty`).
- **Kilitlenme tespiti:** ayrı izleme iş parçacığı bekleme grafiğini kurar, DFS ile döngü arar,
  bloke iş parçacıklarını ve kaynak çekişmesini raporlar, bir "kurban" seçerek kilitlenmeyi çözer.
- **Metrikler:** verim, ortalama bekleme, bloke süreleri, kilitlenme sıklığı, CPU kullanımı.
