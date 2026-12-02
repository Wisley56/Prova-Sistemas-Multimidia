// Adaptacao 1: transmissor sem compressao (PCM L16) ou telefonia (PCMU/G.711)
// Uso: ./tx_pcm <host> <porta> [l16|pcmu]
#include <gst/gst.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static gboolean ao_mensagem(GstBus *, GstMessage *msg, gpointer loop) {
    if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
        GError *err; gst_message_parse_error(msg, &err, nullptr);
        g_printerr("Erro em %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
        g_error_free(err); g_main_loop_quit((GMainLoop *)loop);
    } else if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_EOS) g_main_loop_quit((GMainLoop *)loop);
    return TRUE;
}

int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    int porta        = argc > 2 ? atoi(argv[2]) : 5000;
    bool pcmu        = argc > 3 && strcmp(argv[3], "pcmu") == 0;

    GstElement *pipeline = gst_pipeline_new("transmissor");
    GstElement *fonte  = gst_element_factory_make("audiotestsrc", "fonte");
    GstElement *conv   = gst_element_factory_make("audioconvert", "conv");
    GstElement *resamp = gst_element_factory_make("audioresample", "resamp");
    GstElement *filtro = gst_element_factory_make("capsfilter", "filtro");
    GstElement *enc    = pcmu ? gst_element_factory_make("mulawenc", "enc") : nullptr;
    GstElement *pay    = gst_element_factory_make(pcmu ? "rtppcmupay" : "rtpL16pay", "pay");
    GstElement *sink   = gst_element_factory_make("udpsink", "sink");
    if (!pipeline || !fonte || !conv || !resamp || !filtro || !pay || !sink || (pcmu && !enc)) {
        g_printerr("Elemento nao encontrado\n"); return 1;
    }

    g_object_set(fonte, "is-live", TRUE, "freq", 440.0, nullptr);
    // PCMU: 8 kHz mono (telefonia). L16: 44,1 kHz estereo, 16 bits big-endian (exigido pelo rtpL16pay)
    GstCaps *caps = gst_caps_from_string(pcmu ? "audio/x-raw,rate=8000,channels=1"
                                              : "audio/x-raw,format=S16BE,rate=44100,channels=2");
    g_object_set(filtro, "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(sink, "host", host, "port", porta, nullptr);

    gst_bin_add_many(GST_BIN(pipeline), fonte, conv, resamp, filtro, pay, sink, nullptr);
    gboolean ok;
    if (pcmu) {
        gst_bin_add(GST_BIN(pipeline), enc);
        ok = gst_element_link_many(fonte, conv, resamp, filtro, enc, pay, sink, nullptr);
    } else {
        ok = gst_element_link_many(fonte, conv, resamp, filtro, pay, sink, nullptr);
    }
    if (!ok) { g_printerr("Falha ao ligar\n"); return 1; }

    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_bus_add_watch(bus, ao_mensagem, loop);
    gst_object_unref(bus);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    printf("Transmitindo %s para %s:%d\n", pcmu ? "PCMU 8 kHz" : "L16 44,1 kHz", host, porta);
    g_main_loop_run(loop);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    g_main_loop_unref(loop);
    return 0;
}
