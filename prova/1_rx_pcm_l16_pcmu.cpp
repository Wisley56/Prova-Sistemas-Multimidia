// Adaptacao 1 (receptor): L16 ou PCMU, com jitter buffer e estatisticas (incluindo avg-jitter)
// Uso: ./rx_pcm <porta> [latencia_ms] [l16|pcmu] [sink]
#include <gst/gst.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static GstElement *jb;

static gboolean placar(gpointer) {
    GstStructure *st = nullptr;
    guint64 ok = 0, lost = 0, late = 0, jit = 0;
    g_object_get(jb, "stats", &st, nullptr);
    if (st) {
        gst_structure_get(st, "num-pushed", G_TYPE_UINT64, &ok, "num-lost", G_TYPE_UINT64, &lost,
                          "num-late", G_TYPE_UINT64, &late, "avg-jitter", G_TYPE_UINT64, &jit, nullptr);
        gst_structure_free(st);
    }
    printf("recebidos=%llu perdidos=%llu atrasados=%llu jitter_medio=%.2f ms\n",
           (unsigned long long)ok, (unsigned long long)lost, (unsigned long long)late, jit / 1e6);
    return G_SOURCE_CONTINUE;
}

static gboolean ao_mensagem(GstBus *, GstMessage *msg, gpointer loop) {
    if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
        GError *err; gst_message_parse_error(msg, &err, nullptr);
        g_printerr("Erro: %s\n", err->message); g_error_free(err);
        g_main_loop_quit((GMainLoop *)loop);
    }
    return TRUE;
}

int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    int porta    = argc > 1 ? atoi(argv[1]) : 5000;
    int latencia = argc > 2 ? atoi(argv[2]) : 200;
    bool pcmu    = argc > 3 && strcmp(argv[3], "pcmu") == 0;
    const char *saida = argc > 4 ? argv[4] : "autoaudiosink";

    GstElement *pipeline = gst_pipeline_new("receptor");
    GstElement *src   = gst_element_factory_make("udpsrc", nullptr);
    jb                = gst_element_factory_make("rtpjitterbuffer", nullptr);
    GstElement *depay = gst_element_factory_make(pcmu ? "rtppcmudepay" : "rtpL16depay", nullptr);
    GstElement *dec   = pcmu ? gst_element_factory_make("mulawdec", nullptr) : nullptr;
    GstElement *conv  = gst_element_factory_make("audioconvert", nullptr);
    GstElement *res   = gst_element_factory_make("audioresample", nullptr);
    GstElement *sink  = gst_element_factory_make(saida, nullptr);
    if (!pipeline || !src || !jb || !depay || !conv || !res || !sink || (pcmu && !dec)) return 1;

    GstCaps *caps = gst_caps_from_string(pcmu
        ? "application/x-rtp,media=audio,clock-rate=8000,encoding-name=PCMU,payload=0"
        : "application/x-rtp,media=audio,clock-rate=44100,encoding-name=L16,encoding-params=2,channels=2,payload=96");
    g_object_set(src, "port", porta, "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(jb, "latency", latencia, "do-lost", TRUE, nullptr);

    gst_bin_add_many(GST_BIN(pipeline), src, jb, depay, conv, res, sink, nullptr);
    gboolean ok;
    if (pcmu) {
        gst_bin_add(GST_BIN(pipeline), dec);
        ok = gst_element_link_many(src, jb, depay, dec, conv, res, sink, nullptr);
    } else {
        ok = gst_element_link_many(src, jb, depay, conv, res, sink, nullptr);
    }
    if (!ok) { g_printerr("Falha ao ligar\n"); return 1; }

    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_bus_add_watch(bus, ao_mensagem, loop);
    gst_object_unref(bus);
    g_timeout_add_seconds(1, placar, nullptr);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    g_main_loop_run(loop);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    return 0;
}
