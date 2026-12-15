#include "monitor.h"
#include "a2ext_pins.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *const states[] = {"rolling","armed","triggered","frozen","lost"};
static const char *const directions[] = {"rw","r","w"};
static char output[512];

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

static void command(const monitor_t *m, char *line) {
    char *v[5];
    unsigned n = 0;
    for (char *p=strtok(line," \t"); p && n<5; p=strtok(NULL," \t")) v[n++] = p;
    if (!n) return;
    if (n == 1 && !strcmp(v[0],"help")) {
        emit("{\"usage\":\"status | pins | arm [r/w/rw HEX [HEX]] | watch r/w/rw HEX [HEX] | trace [1..8192] | dump main/aux HEX 1..64\"}");
        return;
    }
    if (n == 2 && !strcmp(v[0],"ping") && strlen(v[1]) == 8 && strspn(v[1],"0123456789abcdef")==8) {
        snprintf(output,sizeof output,"{\"a2ext_debug\":1,\"pong\":\"%s\"}",v[1]);
        emit(output);
        return;
    }
    request_t q = {.filter={BOTH,0,0xffff}};
    if (!parse(v,n,&q)) {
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
    if (!r.running) {
        emit("{\"error\":\"capture failed to start\"}");
        return;
    }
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
        snprintf(output,sizeof output,"{\"epoch\":%u,\"bank\":\"%s\",\"addr\":\"%04X\",\"shadow\":\"%s\"}",
                 (unsigned)t.capture.epoch,v[1],q.filter.first,bytes);
        emit(output);
        return;
    }
    if (q.op == TRACE && (t.state == LOST || t.state == ARMED)) {
        emit(t.state == LOST ? "{\"error\":\"capture gap, rearm required\"}" :
                               "{\"error\":\"waiting for trigger\"}");
        return;
    }
    unsigned rows = q.op == TRACE ? (q.count < t.count ? q.count : t.count) : 0;
    snprintf(output,sizeof output,"{\"model\":\"%s\",\"state\":\"%s\",\"cycles\":%u,\"blocks\":%u,"
        "\"epoch\":%u,\"overflows\":%u,\"resets\":%u,\"uart_drops\":%u,\"count\":%u,"
        "\"filter\":\"%s %04X %04X\",\"known\":\"%08X\",\"switches\":\"%08X\","
        "\"reads\":\"observational\",\"rows\":%u}",
        r.iie?"IIe":"II+",states[t.state],(unsigned)t.cycles,(unsigned)t.capture.blocks,
        (unsigned)t.capture.epoch,(unsigned)t.capture.overflows,(unsigned)r.resets,
        (unsigned)a2ext_callback_drops(),(unsigned)t.count,directions[t.filter.direction],
        t.filter.first,t.filter.last,(unsigned)r.known,(unsigned)(r.switches & r.known),rows);
    emit(output);
    for (unsigned i=rows; i; --i) {
        entry_t e = m->ring[(t.head + TRACE_SIZE - i) % TRACE_SIZE];
        a2ext_cycle_t c = a2ext_decode_cycle(e.low,e.high);
        snprintf(output,sizeof output,"{\"cycle\":%u,\"op\":\"%c\",\"addr\":\"%04X\",\"sample\":\"%02X\","
            "\"reset\":%d,\"devsel\":%d,\"iosel\":%d,\"iostrb\":%d}",
            (unsigned)e.cycle,c.read ? 'R':'W',c.address,c.data,
            c.reset,c.devsel,c.iosel,c.iostrb);
        emit(output);
    }
}

void console_byte(const monitor_t *m, uint8_t byte) {
    static char line[80];
    static unsigned pos;
    static bool bad;
    if (byte == 0x14 || byte == '\r' || byte == '\n') {
        if (byte == 0x14) { strcpy(line,"status"); pos = 6; bad = false; }
        if (bad) emit("{\"error\":\"bad input line\"}");
        else if (pos) { line[pos] = 0; command(m,line); }
        if (bad || pos) emit("{\"end\":true}");
        pos = 0;
        bad = false;
    } else if (byte == 8 || byte == 127) {
        if (pos) --pos;
    } else if (pos < sizeof line-1 && (byte == '\t' || (byte >= 32 && byte <= 126))) {
        line[pos++] = tolower(byte);
    } else bad = true;
}
