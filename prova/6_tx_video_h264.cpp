// Adaptacao 4: o transmissor de audio adaptado para VIDEO H.264 por RTP
// videotestsrc -> capsfilter -> videoconvert -> x264enc -> rtph264pay -> udpsink
// Uso: ./tx_video <host> <porta> [largura altura fps bitrate_kbps]
#include <gst/gst.h>
#include <cstdio>
#include <cstdlib>

static gboolean ao_mensagem(GstBus *, GstMessage *msg, gpointer loop) {
    if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
        GError *err; gst_message_parse_error(msg, &err, nullptr);
        g_printerr("Erro em %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
        g_error_free(err); g_main_loop_quit((GMainLoop *)loop);
    }
    return TRUE;
}

int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    int porta   = argc > 2 ? atoi(argv[2]) : 5004;
    int largura = argc > 3 ? atoi(argv[3]) : 640;
    int altura  = argc > 4 ? atoi(argv[4]) : 360;
    int fps     = argc > 5 ? atoi(argv[5]) : 25;
    int kbps    = argc > 6 ? atoi(argv[6]) : 800;

    GstElement *pipeline = gst_pipeline_new("tx-video");
    GstElement *src    = gst_element_factory_make("videotestsrc", "src");   // webcam: autovideosrc / mfvideosrc
    GstElement *filtro = gst_element_factory_make("capsfilter", "filtro");
    GstElement *conv   = gst_element_factory_make("videoconvert", "conv");
    GstElement *enc    = gst_element_factory_make("x264enc", "enc");
    GstElement *pay    = gst_element_factory_make("rtph264pay", "pay");
    GstElement *sink   = gst_element_factory_make("udpsink", "sink");
    if (!pipeline || !src || !filtro || !conv || !enc || !pay || !sink) {
        g_printerr("Elemento nao encontrado\n"); return 1;
    }

    g_object_set(src, "is-live", TRUE, "pattern", 18 /* ball */, nullptr);
    GstCaps *caps = gst_caps_new_simple("video/x-raw",
        "width", G_TYPE_INT, largura, "height", G_TYPE_INT, altura,
        "framerate", GST_TYPE_FRACTION, fps, 1, nullptr);
    g_object_set(filtro, "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(enc, "bitrate", kbps, "key-int-max", fps, nullptr);       // keyframe a cada 1 s
    gst_util_set_object_arg(G_OBJECT(enc), "tune", "zerolatency");         // enums por texto
    gst_util_set_object_arg(G_OBJECT(enc), "speed-preset", "ultrafast");
    g_object_set(pay, "pt", 96, "config-interval", 1, nullptr);            // SPS/PPS a cada 1 s
    g_object_set(sink, "host", host, "port", porta, "sync", FALSE, nullptr);

    gst_bin_add_many(GST_BIN(pipeline), src, filtro, conv, enc, pay, sink, nullptr);
    if (!gst_element_link_many(src, filtro, conv, enc, pay, sink, nullptr)) {
        g_printerr("Falha ao ligar\n"); return 1;
    }

    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_bus_add_watch(bus, ao_mensagem, loop);
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    printf("Video %dx%d@%d, %d kbps -> %s:%d\n", largura, altura, fps, kbps, host, porta);
    g_main_loop_run(loop);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    g_main_loop_unref(loop);
    return 0;
}
