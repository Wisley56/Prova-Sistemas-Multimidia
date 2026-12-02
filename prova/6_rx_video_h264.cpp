// Adaptacao 4 (receptor): udpsrc -> rtpjitterbuffer -> rtph264depay -> h264parse -> avdec_h264 -> videoconvert -> autovideosink
// Uso: ./rx_video <porta> [latencia_ms] [sink]
#include <gst/gst.h>
#include <cstdio>
#include <cstdlib>

static GstElement *jb;

static gboolean placar(gpointer) {
    GstStructure *st = nullptr; guint64 ok = 0, lost = 0, late = 0;
    g_object_get(jb, "stats", &st, nullptr);
    if (st) {
        gst_structure_get(st, "num-pushed", G_TYPE_UINT64, &ok, "num-lost", G_TYPE_UINT64, &lost,
                          "num-late", G_TYPE_UINT64, &late, nullptr);
        gst_structure_free(st);
    }
    printf("recebidos=%llu perdidos=%llu atrasados=%llu\n",
           (unsigned long long)ok, (unsigned long long)lost, (unsigned long long)late);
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
    int porta    = argc > 1 ? atoi(argv[1]) : 5004;
    int latencia = argc > 2 ? atoi(argv[2]) : 100;
    const char *saida = argc > 3 ? argv[3] : "autovideosink";

    GstElement *pipeline = gst_pipeline_new("rx-video");
    GstElement *src   = gst_element_factory_make("udpsrc", nullptr);
    jb                = gst_element_factory_make("rtpjitterbuffer", nullptr);
    GstElement *depay = gst_element_factory_make("rtph264depay", nullptr);
    GstElement *parse = gst_element_factory_make("h264parse", nullptr);
    GstElement *dec   = gst_element_factory_make("avdec_h264", nullptr);
    GstElement *conv  = gst_element_factory_make("videoconvert", nullptr);
    GstElement *sink  = gst_element_factory_make(saida, nullptr);
    if (!pipeline || !src || !jb || !depay || !parse || !dec || !conv || !sink) {
        g_printerr("Elemento nao encontrado\n"); return 1;
    }

    GstCaps *caps = gst_caps_from_string(
        "application/x-rtp,media=video,clock-rate=90000,encoding-name=H264,payload=96");
    g_object_set(src, "port", porta, "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(jb, "latency", latencia, "do-lost", TRUE, nullptr);

    gst_bin_add_many(GST_BIN(pipeline), src, jb, depay, parse, dec, conv, sink, nullptr);
    if (!gst_element_link_many(src, jb, depay, parse, dec, conv, sink, nullptr)) {
        g_printerr("Falha ao ligar\n"); return 1;
    }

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
