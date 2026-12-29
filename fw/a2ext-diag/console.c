#include "monitor.h"
#include "bus.h"
#include "mailbox.h"
#include "a2ext_pins.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *const states[] = {"rolling","armed","triggered","frozen","lost"};
static const char *const directions[] = {"rw","r","w"};
static char output[1152];

static bool number(const char *s, unsigned base, unsigned max, unsigned *value) {
    unsigned n = 0;
    if (!*s) return false;
    for (; *s; ++s) {
        unsigned digit = isdigit((unsigned char)*s) ? *s-'0' : *s-'a'+10;
        if (!isxdigit((unsigned char)*s) || digit >= base || (n = n*base + digit) > max) return false;
    }
    *value = n;
    return true;
}

static bool parse(char **v, unsigned n, request_t *q) {
    unsigned start, end;
    if (!strcmp(v[0],"status")) return n == 1;
    if (!strcmp(v[0],"model")) {
        if (n == 1) return true; // Same read-only snapshot as status.
        if (n != 2) return false;
        q->op = SET_MODEL;
        if (!strcmp(v[1],"auto")) q->setting = MODEL_AUTO;
        else if (!strcmp(v[1],"iie")) q->setting = MODEL_IIE;
        else if (!strcmp(v[1],"iiplus") || !strcmp(v[1],"ii+")) q->setting = MODEL_IIPLUS;
        else return false;
        return true;
    }
    if (!strcmp(v[0],"pins")) {
        q->op = PINS;
        return n == 1;
    }
    if (!strcmp(v[0],"trace")) {
        q->op = TRACE;
        q->count = 32;
        return n == 1 || (n == 2 && number(v[1],10,TRACE_SIZE,&q->count) && q->count);
    }
    if (!strcmp(v[0],"dump")) {
        q->op = DUMP;
        if (n != 4 || !number(v[2],16,0xbfff,&start) ||
            !number(v[3],10,DUMP_SIZE,&q->count) || !q->count || start+q->count > 0xc000)
            return false;
        q->filter.first = start;
        q->aux = !strcmp(v[1],"aux");
        return q->aux || !strcmp(v[1],"main");
    }
    if (!strcmp(v[0],"watch")) q->op = WATCH;
    else if (!strcmp(v[0],"arm")) q->op = ARM;
    else return false;
    if (n == 1 && q->op == ARM) return true;
    if ((n != 3 && n != 4) || !number(v[2],16,0xffff,&start)) return false;
    end = start;
    if (n == 4 && (!number(v[3],16,0xffff,&end) || end < start)) return false;
    for (unsigned i=0; i<3; ++i) {
        if (!strcmp(v[1],directions[i])) {
            q->filter = (filter_t){i,start,end};
            return true;
        }
    }
    return false;
}

static void receive_text(void) {
    uint8_t bytes[64];
    unsigned n = mail_read(&from_apple, bytes, sizeof bytes);
    int pos = snprintf(output, sizeof output, "{\"received\":%u,\"text\":\"", n);
    for (unsigned i=0; i<n; ++i) {
        uint8_t c = bytes[i];
        if (c < 32 || c >= 127 || c == '"' || c == '\\')
            pos += snprintf(output+pos, sizeof output-pos, "\\u%04x", c);
        else output[pos++] = c;
    }
    strcpy(output+pos, "\"}");
    emit(output);
}

static void command(console_t *in, char *line) {
    while (*line == ' ' || *line == '\t') ++line;
    // Fold command words only. Preserve send payload case and spacing.
    char *arg = line;
    while (*arg && *arg != ' ' && *arg != '\t') {
        *arg = tolower((unsigned char)*arg);
        ++arg;
    }
    if (arg-line == 4 && !memcmp(line, "send", 4)) {
        if (!*arg || !*++arg) { emit("{\"error\":\"send requires text\"}"); return; }
        if (!rom_enabled()) { emit("{\"error\":\"enable ROM first\"}"); return; }
        unsigned n = strlen(arg);
        if (!mail_write(&to_apple, (const uint8_t *)arg, n)) {
            emit("{\"error\":\"send queue full\"}");
            return;
        }
        snprintf(output, sizeof output, "{\"queued\":%u}", n);
        emit(output);
        return;
    }
    for (; *arg; ++arg) *arg = tolower((unsigned char)*arg);
    char *v[5];
    unsigned n = 0;
    for (char *p=strtok(line," \t"); p && n<5; p=strtok(NULL," \t")) v[n++] = p;
    if (!n) return;
    if (n == 1 && !strcmp(v[0],"help")) {
        emit("{\"usage\":\"status | rom [on/off] | send TEXT | recv | irq on/off | nmi on/off | model [auto/iie/iiplus] | pins | arm [r/w/rw HEX [HEX]] | watch r/w/rw HEX [HEX] | trace [1..8192] | dump main/aux HEX 1..64\"}");
        return;
    }
    if (n == 2 && !strcmp(v[0],"ping") && strlen(v[1]) == 8 && strspn(v[1],"0123456789abcdef")==8) {
        snprintf(output,sizeof output,"{\"a2ext_debug\":1,\"pong\":\"%s\"}",v[1]);
        emit(output);
        return;
    }
    request_t q = {.filter={BOTH,0,0xffff}};
    if (n == 1 && !strcmp(v[0],"recv")) { receive_text(); return; }
    if (n == 2 && (!strcmp(v[0],"irq") || !strcmp(v[0],"nmi")) &&
        (!strcmp(v[1],"on") || !strcmp(v[1],"off"))) {
        bool on = !strcmp(v[1],"on");
        if (on && !demo_bus_started()) { emit("{\"error\":\"ROM not running\"}"); return; }
        if (!strcmp(v[0],"irq")) a2ext_irq(on);
        else a2ext_nmi(on);
        if (on && !demo_bus_started()) { a2ext_irq(false); a2ext_nmi(false); }
        q.op = PINS;
    } else if (!strcmp(v[0],"rom") && (n == 1 || (n == 2 &&
        (!strcmp(v[1],"on") || !strcmp(v[1],"off"))))) {
        if (n == 2) rom_set_enabled(!strcmp(v[1],"on"));
    } else if (!parse(v,n,&q)) {
        emit("{\"error\":\"invalid command, try help\"}");
        return;
    }
    reply_t r;
    submit(&q,&r);
    trace_info_t t = r.info;
    if (q.op == PINS) {
        a2ext_cycle_t c = a2ext_decode_cycle(r.pins,r.pins >> 16);
#define PIN(name) (int)((r.pins >> A2EXT_GPIO_##name) & 1)
        snprintf(output,sizeof output,"{\"instant\":true,\"addr\":\"%04X\",\"sample\":\"%02X\","
            "\"rw\":%d,\"phi0\":%d,\"res_n\":%d,\"iosel_n\":%d,\"iostrb_n\":%d,"
            "\"devsel_n\":%d,\"irq_n\":%d,\"nmi_n\":%d,\"sync\":%d}",
            c.address,c.data,c.read,PIN(PHI0),PIN(RES_N),PIN(IOSEL_N),PIN(IOSTRB_N),
            PIN(DEVSEL_N),PIN(IRQ_N),PIN(NMI_N),PIN(SYNC));
#undef PIN
        emit(output);
        return;
    }
    if (!r.running && q.op != STATUS) {
        emit("{\"error\":\"capture failed to start\"}");
        return;
    }
    const char *model = !r.identified ? "unknown" : r.iie ? "IIe" : "II+";
    const char *source = r.manual ? "manual" : "auto";
    if (q.op == DUMP) {
        if (q.aux && !r.iie) {
            emit("{\"error\":\"no aux bank on II/II+\"}");
            return;
        }
        char bytes[3*DUMP_SIZE+1];
        for (unsigned i=0; i<q.count; ++i) {
            if (r.bytes[i]<0) strcpy(bytes+3*i,"?? ");
            else snprintf(bytes+3*i,4,"%02X ",(unsigned)(uint8_t)r.bytes[i]);
        }
        bytes[3*q.count-1] = 0;
        snprintf(output,sizeof output,"{\"model\":\"%s\",\"model_source\":\"%s\",\"epoch\":%u,\"bank\":\"%s\",\"addr\":\"%04X\",\"shadow\":\"%s\"}",
                 model,source,(unsigned)t.capture.epoch,v[1],q.filter.first,bytes);
        emit(output);
        return;
    }
    if (q.op == TRACE && (t.state == LOST || t.state == ARMED)) {
        emit(t.state == LOST ? "{\"error\":\"capture gap, rearm required\"}" :
                               "{\"error\":\"waiting for trigger\"}");
        return;
    }
    unsigned rows = q.op == TRACE ? (q.count < t.count ? q.count : t.count) : 0;
    demo_rom_stats_t bus = demo_rom_stats();
    const char *fault = rom_fault();
    const char *state = fault ? "fault" : !rom_enabled() ? "off" :
                        demo_bus_started() ? "running" : "waiting";
    snprintf(output,sizeof output,"{\"serial\":\"%s\",\"model\":\"%s\",\"model_source\":\"%s\",\"state\":\"%s\",\"cycles\":%u,\"blocks\":%u,"
        "\"epoch\":%u,\"overflows\":%u,\"resets\":%u,\"uart_drops\":%u,\"count\":%u,"
        "\"filter\":\"%s %04X %04X\",\"known\":\"%08X\",\"switches\":\"%08X\","
        "\"reads\":\"observational\",\"rows\":%u,\"capture\":%s,\"rom\":\"%s\","
        "\"fault\":\"%s\",\"selected\":%s,\"rom_cycles\":%u,\"rom_reads\":%u,\"queued\":%u,"
        "\"driven\":%u,\"missed\":%u,\"late_xor\":\"%08X\",\"slot_cycles\":%u,"
        "\"last_slot\":\"%04X\",\"iosel\":%u,\"last_iosel\":\"%04X\","
        "\"c8\":%u,\"iostrb\":%u,\"owned8\":%u,\"queued8\":%u,\"driven8\":%u,\"cfff\":%u,"
        "\"status_reads\":%u,\"data_reads\":%u,\"data_writes\":%u,\"reg_missed\":%u,\"late_tx\":%u,"
        "\"send_pending\":%u,\"recv_pending\":%u,\"recv_drops\":%u}",
        A2EXT_DEBUG_NAME, model,source,states[t.state],(unsigned)t.cycles,(unsigned)t.capture.blocks,
        (unsigned)t.capture.epoch,(unsigned)t.capture.overflows,(unsigned)r.resets,
        (unsigned)a2ext_callback_drops(),(unsigned)t.count,directions[t.filter.direction],
        t.filter.first,t.filter.last,(unsigned)r.known,(unsigned)(r.switches & r.known),rows,
        r.running ? "true" : "false",state,fault ? fault : "none",demo_slot_selected() ? "true" : "false",
        (unsigned)bus.cycles,(unsigned)bus.rom_reads,(unsigned)bus.queued,(unsigned)bus.driven,
        (unsigned)bus.missed,(unsigned)bus.late_diff,(unsigned)bus.slot_cycles,
        a2ext_decode_cycle(bus.last_slot,0).address,(unsigned)bus.iosel_cycles,(unsigned)bus.last_iosel,
        (unsigned)bus.c8_reads,(unsigned)bus.c8_strobes,(unsigned)bus.c8_owned,(unsigned)bus.c8_queued,
        (unsigned)bus.c8_driven,(unsigned)bus.releases,
        (unsigned)bus.status_reads,(unsigned)bus.data_reads,(unsigned)bus.data_writes,(unsigned)bus.reg_missed,
        (unsigned)bus.late_tx,
        mail_count(&to_apple),mail_count(&from_apple),
        (unsigned)bus.rx_drops);
    emit(output);
    in->head = t.head;
    in->rows = rows;
}

// The trace is frozen. Format just one row when the previous line has drained.
bool console_next(console_t *in, const monitor_t *m) {
    if (in->rows) {
        entry_t e = m->ring[(in->head + TRACE_SIZE - in->rows) % TRACE_SIZE];
        --in->rows;
        a2ext_cycle_t c = a2ext_decode_cycle(e.low,e.high);
        snprintf(output,sizeof output,"{\"cycle\":%u,\"op\":\"%c\",\"addr\":\"%04X\",\"sample\":\"%02X\","
            "\"reset\":%d,\"devsel\":%d,\"iosel\":%d,\"iostrb\":%d}",
            (unsigned)e.cycle,c.read ? 'R':'W',c.address,c.data,
            c.reset,c.devsel,c.iosel,c.iostrb);
        emit(output);
    } else if (in->end_pending) {
        in->end_pending = false;
        emit("{\"end\":true}");
    } else return false;
    return true;
}

void console_byte(console_t *in, uint8_t byte) {
    if (byte == 0x14 || byte == '\r' || byte == '\n') {
        if (byte == 0x14) { strcpy(in->line,"status"); in->pos = 6; in->bad = false; }
        if (in->bad) emit("{\"error\":\"bad input line\"}");
        else if (in->pos) { in->line[in->pos] = 0; command(in,in->line); }
        in->end_pending = in->bad || in->pos;
        in->pos = 0;
        in->bad = false;
    } else if (byte == 8 || byte == 127) {
        if (in->pos) --in->pos;
    } else if (in->pos < sizeof in->line-1 && (byte == '\t' || (byte >= 32 && byte <= 126))) {
        in->line[in->pos++] = byte;
    } else in->bad = true;
}
