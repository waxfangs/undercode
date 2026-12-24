/* UNDERCODE - what a code says about itself (see about.h) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "about.h"

/* where a product's number was given out (GS1 prefixes): the company's home, not always where it was made */
static const struct { short a, b; const char *where; } PLACE[] = {
    {0,19,"USA / Canada"},{30,39,"USA (pharmacy)"},{60,139,"USA / Canada"},{300,379,"France"},{380,380,"Bulgaria"},{383,383,"Slovenia"},{385,385,"Croatia"},
    {387,387,"Bosnia"},{389,389,"Montenegro"},{400,440,"Germany"},{450,459,"Japan"},{460,469,"Russia"},{470,470,"Kyrgyzstan"},{471,471,"Taiwan"},{474,474,"Estonia"},
    {475,475,"Latvia"},{476,476,"Azerbaijan"},{477,477,"Lithuania"},{478,478,"Uzbekistan"},{479,479,"Sri Lanka"},{480,480,"Philippines"},{481,481,"Belarus"},
    {482,482,"Ukraine"},{484,484,"Moldova"},{485,485,"Armenia"},{486,486,"Georgia"},{487,487,"Kazakhstan"},{489,489,"Hong Kong"},{490,499,"Japan"},
    {500,509,"United Kingdom"},{520,521,"Greece"},{528,528,"Lebanon"},{529,529,"Cyprus"},{530,530,"Albania"},{531,531,"North Macedonia"},{535,535,"Malta"},
    {539,539,"Ireland"},{540,549,"Belgium / Luxembourg"},{560,560,"Portugal"},{569,569,"Iceland"},{570,579,"Denmark"},{590,590,"Poland"},{594,594,"Romania"},
    {599,599,"Hungary"},{600,601,"South Africa"},{611,611,"Morocco"},{619,619,"Tunisia"},{622,622,"Egypt"},{625,625,"Jordan"},{626,626,"Iran"},
    {628,628,"Saudi Arabia"},{629,629,"UAE"},{640,649,"Finland"},{690,699,"China"},{700,709,"Norway"},{729,729,"Israel"},{730,739,"Sweden"},{740,740,"Guatemala"},
    {750,750,"Mexico"},{754,755,"Canada"},{759,759,"Venezuela"},{760,769,"Switzerland"},{770,771,"Colombia"},{773,773,"Uruguay"},{775,775,"Peru"},{777,777,"Bolivia"},
    {778,779,"Argentina"},{780,780,"Chile"},{784,784,"Paraguay"},{786,786,"Ecuador"},{789,790,"Brazil"},{800,839,"Italy"},{840,849,"Spain"},{850,850,"Cuba"},
    {858,858,"Slovakia"},{859,859,"Czechia"},{860,860,"Serbia"},{865,865,"Mongolia"},{868,869,"Turkey"},{870,879,"Netherlands"},{880,880,"South Korea"},
    {884,884,"Cambodia"},{885,885,"Thailand"},{888,888,"Singapore"},{890,890,"India"},{893,893,"Vietnam"},{896,896,"Pakistan"},{899,899,"Indonesia"},
    {900,919,"Austria"},{930,939,"Australia"},{940,949,"New Zealand"},{955,955,"Malaysia"},{958,958,"Macau"},
};

static int digits(const char *s) { int n = 0; for (; s[n]; n++) if (s[n] < '0' || s[n] > '9') return 0; return n; }
static int checks(const char *s, int n)          /* the last digit of a product number guards the others */
{
    int t = 0;
    for (int i = 0; i < n - 1; i++) t += (s[n - 2 - i] - '0') * (i % 2 ? 1 : 3);
    return (10 - t % 10) % 10 == s[n - 1] - '0';
}
static int product(const char *s, char out[14])  /* as 13 digits */
{
    int n = digits(s);
    if ((n != 12 && n != 13) || !checks(s, n)) return 0;
    snprintf(out, 14, "%s%s", n == 12 ? "0" : "", s);
    return 1;
}
static int starts(const char *s, const char *with)      /* capitals or not */
{
    for (; *with; s++, with++) { char c = *s >= 'A' && *s <= 'Z' ? (char)(*s + 32) : *s; if (c != *with) return 0; }
    return 1;
}

void about(const char *s, About *a)
{
    char p[14];
    int n = digits(s), len = (int)strlen(s);
    memset(a, 0, sizeof(*a));
#define SAY(o, k, ...) do { a->sort = o; snprintf(a->kind, sizeof(a->kind), "%s", k); snprintf(a->more, sizeof(a->more), __VA_ARGS__); return; } while (0)
    if (product(s, p)) {
        int f = atoi((char[]){ p[0], p[1], p[2], 0 });
        if (f == 978 || f == 979) do { a->look = LOOK_BOOK; SAY(K_BOOK, "BOOK", "ISBN"); } while (0);
        if (f == 977) SAY(K_BOOK, "MAGAZINE", "ISSN");
        if ((f >= 20 && f <= 29) || (f >= 40 && f <= 49) || (f >= 200 && f <= 299)) SAY(K_PRODUCT, "PRODUCT", "a shop's own label");
        a->look = LOOK_PRODUCT;
        for (size_t i = 0; i < sizeof(PLACE) / sizeof(PLACE[0]); i++) if (f >= PLACE[i].a && f <= PLACE[i].b) { a->place = PLACE[i].where; SAY(K_PRODUCT, "PRODUCT", "%s", PLACE[i].where); };
        SAY(K_PRODUCT, "PRODUCT", "origin unknown");
    }
    if (n == 8 && checks(s, 8)) { a->look = LOOK_PRODUCT; SAY(K_PRODUCT, "PRODUCT", "a small one"); };
    if (n) SAY(K_NUMBER, "NUMBER", "%d digits", n);
    if (starts(s, "http://") || starts(s, "https://")) { const char *h = strstr(s, "//") + 2; SAY(K_LINK, "LINK", "%.*s", (int)(strcspn(h, "/?#:") > 40 ? 40 : strcspn(h, "/?#:")), h); }
    if (starts(s, "wifi:")) SAY(K_OTHER, "WI-FI", "a network's key");
    if (starts(s, "begin:vcard") || starts(s, "mecard:")) SAY(K_OTHER, "PERSON", "a contact card");
    if (starts(s, "mailto:") || starts(s, "tel:") || starts(s, "sms")) SAY(K_OTHER, "CONTACT", "%.40s", strchr(s, ':') ? strchr(s, ':') + 1 : s);
    if (starts(s, "geo:")) SAY(K_OTHER, "PLACE", "%.40s", s + 4);
    SAY(K_WORDS, "WORDS", "%d letters", len);
}

/* ---------- stripes ---------- */

static const char *const C128[107] = {
"212222","222122","222221","121223","121322","131222","122213","122312","132212","221213","221312","231212","112232","122132","122231","113222","123122","123221","223211","221132","221231","213212","223112","312131","311222","321122","321221","312212","322112","322211","212123","212321","232121","111323","131123","131321","112313","132113","132311","211313","231113","231311","112133","112331","132131","113123","113321","133121","313121","211331","231131","213113","213311","213131","311123","311321","331121","312113","312311","332111","314111","221411","431111","111224","111422","121124","121421","141122","141221","112214","112412","122114","122411","142112","142211","241211","221114","413111","241112","134111","111242","121142","121241","114212","124112","124211","411212","421112","421211","212141","214121","412121","111143","111341","131141","114113","114311","411113","411311","113141","114131","311141","411131","211412","211214","211232","2331112" };

int stripes(const char *s, unsigned char *w, int max, int *modules)
{
    static const char *const E[10] = { "3211","2221","2122","1411","1132","1231","1114","1312","1213","3112" };
    static const char *const SIDE[10] = { "000000","001011","001101","001110","010011","011001","011100","010101","010110","011010" };
    char p[14];
    int n = 0, len = (int)strlen(s);
#define ADD(str) do { for (const char *q = (str); *q; q++) { if (n >= max) return 0; w[n++] = (unsigned char)(*q - '0'); } } while (0)
    if (product(s, p)) {                         /* the same stripes as on the packet */
        ADD("111");
        for (int i = 1; i < 7; i++) {
            const char *e = E[p[i] - '0'];
            char back[5] = { e[3], e[2], e[1], e[0], 0 };
            ADD(SIDE[p[0] - '0'][i - 1] == '1' ? back : e);
        }
        ADD("11111");
        for (int i = 7; i < 13; i++) ADD(E[p[i] - '0']);
        ADD("111");
    } else {                                     /* Code 128, letters as they are */
        if (len < 1 || len > 27) return 0;
        int sum = 104;
        ADD(C128[104]);
        for (int i = 0; i < len; i++) {
            if (s[i] < 32 || s[i] > 126) return 0;
            ADD(C128[s[i] - 32]);
            sum += (i + 1) * (s[i] - 32);
        }
        ADD(C128[sum % 103]); ADD(C128[106]);
    }
    *modules = 0;
    for (int i = 0; i < n; i++) *modules += w[i];
    return n;
}
