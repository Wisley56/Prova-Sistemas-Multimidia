# Adaptações GStreamer (C/C++)

Adaptações em cima do transmissor/receptor Opus RTP das aulas. Todas compiladas e testadas em localhost (GStreamer 1.24, Linux). No Windows, os elementos têm os mesmos nomes.

| Arquivo | O que faz |
|---|---|
| `1_tx_pcm_l16_pcmu.cpp` / `1_rx_pcm_l16_pcmu.cpp` | Áudio sem compressão (L16) ou telefonia G.711 μ-law (PCMU); o receptor mostra o jitter médio |
| `2_tx_arquivo.cpp` | Transmite um arquivo de áudio (WAV/MP3/OGG) com `decodebin` + `pad-added` |
| `3_rx_toca_grava_nivel.cpp` | Receptor que toca e grava em WAV ao mesmo tempo (`tee`) e mostra o nível e o silêncio (`level`) |
| `4_servidor_gtk_volume.cpp` | `servidor.cpp` do repositório final + controle de volume em tempo real |
| `6_tx_video_h264.cpp` / `6_rx_video_h264.cpp` | Vídeo H.264 por RTP com jitter buffer |
| `7_tx_audio_video.cpp` | Áudio (porta 5000) + vídeo (porta 5004) na mesma pipeline |

(A adaptação 5, jitter médio e porcentagem de perda, está dentro do `1_rx_pcm_l16_pcmu.cpp`, na função `placar`.)

## Compilar (MSYS2 MinGW64 ou Linux)

    g++ 1_tx_pcm_l16_pcmu.cpp -o tx_pcm $(pkg-config --cflags --libs gstreamer-1.0)
    g++ 4_servidor_gtk_volume.cpp -o servidor $(pkg-config --cflags --libs gtk+-3.0 gstreamer-1.0)

## Exemplos de execução (inicie o receptor primeiro)

    ./rx_pcm 5000 200 pcmu          ./tx_pcm 127.0.0.1 5000 pcmu
    ./rx_grava 5000 200 saida.wav 10    (com o transmissor Opus das aulas)
    ./tx_arquivo musica.mp3 127.0.0.1 5000
    ./rx_video 5004 100             ./tx_video 127.0.0.1 5004 640 360 25 800
