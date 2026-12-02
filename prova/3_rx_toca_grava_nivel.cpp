// Adaptacao 3: receptor Opus que TOCA e GRAVA em WAV ao mesmo tempo (tee),
// mede o nivel do audio (level) e avisa silencio -- integra a ideia do desafio do Processing.
//                                                        +-> queue -> audioconvert -> audioresample -> autoaudiosink
// udpsrc -> rtpjitterbuffer -> rtpopusdepay -> opusdec -> level -> tee
//                                                        +-> queue -> audioconvert -> wavenc -> filesink
// Uso: ./rx_grava <porta> <latencia_ms> <arquivo.wav> <segundos> [sink]
#include <gst/gst.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static GstElement *pipeline;

static gboolean ao_mensagem(GstBus *, GstMessage *msg, gpointer loop) {
    switch (GST_MESSAGE_TYPE(msg)) {
    case GST_MESSAGE_ERROR: {
        GError *err; gst_message_parse_error(msg, &err, nullptr);
        g_printerr("Erro em %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
        g_error_free(err); g_main_loop_quit((GMainLoop *)loop); break; }
    case GST_MESSAGE_EOS:                       // WAV fechado com cabecalho correto
        printf("Gravacao finalizada\n");
        g_main_loop_quit((GMainLoop *)loop); break;
    case GST_MESSAGE_ELEMENT: {                 // mensagem "level" a cada intervalo
        const GstStructure *st = gst_message_get_structure(msg);
        if (gst_structure_has_name(st, "level")) {
            const GValue *lista = gst_structure_get_value(st, "rms");   // um valor (dB) por canal
            GValueArray *arr = (GValueArray *)g_value_get_boxed(lista);
            double db = g_value_get_double(g_value_array_get_nth(arr, 0));
            printf("nivel=%.1f dB %s\n", db, db < -50.0 ? "[SILENCIO]" : "");
        }
        break; }
    default: break;
    }
    return TRUE;
}

// Depois de N segundos: manda EOS para o wavenc escrever o cabecalho e o arquivo fechar
static gboolean encerrar(gpointer) {
    gst_element_send_event(pipeline, gst_event_new_eos());
    return G_SOURCE_REMOVE;
}

int main(int argc, char *argv[]) {
    gst_init(&argc, &argv);
    if (argc < 5) { g_printerr("Uso: %s <porta> <latencia> <arquivo.wav> <segundos> [sink]\n", argv[0]); return 1; }
    const char *saida = argc > 5 ? argv[5] : "autoaudiosink";

    pipeline = gst_pipeline_new("receptor");
    GstElement *src   = gst_element_factory_make("udpsrc", nullptr);
    GstElement *jb    = gst_element_factory_make("rtpjitterbuffer", nullptr);
    GstElement *depay = gst_element_factory_make("rtpopusdepay", nullptr);
    GstElement *dec   = gst_element_factory_make("opusdec", nullptr);
    GstElement *level = gst_element_factory_make("level", nullptr);
    GstElement *tee   = gst_element_factory_make("tee", nullptr);
    // ramo 1: tocar
    GstElement *q1    = gst_element_factory_make("queue", nullptr);
    GstElement *conv1 = gst_element_factory_make("audioconvert", nullptr);
    GstElement *res1  = gst_element_factory_make("audioresample", nullptr);
    GstElement *sink1 = gst_element_factory_make(saida, nullptr);
    // ramo 2: gravar
    GstElement *q2    = gst_element_factory_make("queue", nullptr);
    GstElement *conv2 = gst_element_factory_make("audioconvert", nullptr);
    GstElement *wav   = gst_element_factory_make("wavenc", nullptr);
    GstElement *file  = gst_element_factory_make("filesink", nullptr);
    if (!pipeline || !src || !jb || !depay || !dec || !level || !tee || !q1 || !conv1 || !res1 ||
        !sink1 || !q2 || !conv2 || !wav || !file) { g_printerr("Elemento nao encontrado\n"); return 1; }

    GstCaps *caps = gst_caps_from_string(
        "application/x-rtp,media=audio,encoding-name=OPUS,clock-rate=48000,payload=96");
    g_object_set(src, "port", atoi(argv[1]), "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(jb, "latency", atoi(argv[2]), "do-lost", TRUE, nullptr);
    g_object_set(dec, "plc", TRUE, nullptr);
    g_object_set(level, "interval", (guint64)500 * GST_MSECOND, "post-messages", TRUE, nullptr);
    g_object_set(file, "location", argv[3], nullptr);

    gst_bin_add_many(GST_BIN(pipeline), src, jb, depay, dec, level, tee,
                     q1, conv1, res1, sink1, q2, conv2, wav, file, nullptr);
    // tronco comum + os dois ramos (link_many pede um pad novo do tee em cada chamada)
    if (!gst_element_link_many(src, jb, depay, dec, level, tee, nullptr) ||
        !gst_element_link_many(tee, q1, conv1, res1, sink1, nullptr) ||
        !gst_element_link_many(tee, q2, conv2, wav, file, nullptr)) {
        g_printerr("Falha ao ligar\n"); return 1;
    }

    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);
    GstBus *bus = gst_element_get_bus(pipeline);
    gst_bus_add_watch(bus, ao_mensagem, loop);
    gst_object_unref(bus);
    g_timeout_add_seconds(atoi(argv[4]), encerrar, nullptr);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    printf("Recebendo e gravando em %s por %s s\n", argv[3], argv[4]);
    g_main_loop_run(loop);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    g_main_loop_unref(loop);
    return 0;
}
