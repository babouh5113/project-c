/* =====================================================================
 *  TÂCHE 1 - MODÈLE DE DONNÉES
 *  Salle et Reservation sont des struct chaînées par un pointeur
 *  "suivant" : on obtient deux LISTES CHAÎNÉES simples allouées
 *  dynamiquement (malloc) -> pas de limite fixe de salles/réservations.
 * ===================================================================== */
typedef struct Salle {
    char   nom[LEN_NOM];
    int    capacite;
    double tarif_horaire;
    char   equipements[LEN_EQ];
    struct Salle *suivant;
} Salle;

typedef enum { CONFIRMEE = 0, ANNULEE = 1 } Statut;

typedef struct Reservation {
    int    id;
    char   nom_client[LEN_NOM];
    char   salle[LEN_NOM];
    char   date[LEN_DATE];        /* AAAA-MM-JJ */
    int    debut;                 /* minutes depuis minuit */
    int    fin;
    int    personnes;
    double tarif;                 /* tarif_horaire x durée (HT) */
    Statut statut;
    struct Reservation *suivant;
} Reservation;

/* TÂCHE 7 - Entrée de la liste d'attente (maillon de la FILE FIFO) */
typedef struct Attente {
    int  id;
    char nom_client[LEN_NOM];
    char salle[LEN_NOM];
    char date[LEN_DATE];
    int  debut, fin, personnes;
    struct Attente *suivant;
} Attente;

typedef struct { Attente *tete, *queue; int taille; } FileAttente;

static Salle       *g_salles = NULL;      /* tête de la liste des salles        */
static Reservation *g_res = NULL;         /* tête de la liste des réservations  */
static Reservation *g_res_fin = NULL;     /* queue : ajout en O(1)              */
static FileAttente  g_attente = { NULL, NULL, 0 };
static int g_prochain_id = 1, g_prochain_att = 1; 



/* =====================================================================
 *  TÂCHE 1 - MODÈLE DE DONNÉES
 *  Salle et Reservation sont des struct chaînées par un pointeur
 *  "suivant" : on obtient deux LISTES CHAÎNÉES simples allouées
 *  dynamiquement (malloc) -> pas de limite fixe de salles/réservations.
 * ===================================================================== */
typedef struct Salle {
    char   nom[LEN_NOM];
    int    capacite;
    double tarif_horaire;
    char   equipements[LEN_EQ];
    struct Salle *suivant;
} Salle;

typedef enum { CONFIRMEE = 0, ANNULEE = 1 } Statut;

typedef struct Reservation {
    int    id;
    char   nom_client[LEN_NOM];
    char   salle[LEN_NOM];
    char   date[LEN_DATE];        /* AAAA-MM-JJ */
    int    debut;                 /* minutes depuis minuit */
    int    fin;
    int    personnes;
    double tarif;                 /* tarif_horaire x durée (HT) */
    Statut statut;
    struct Reservation *suivant;
} Reservation;

/* TÂCHE 7 - Entrée de la liste d'attente (maillon de la FILE FIFO) */
typedef struct Attente {
    int  id;
    char nom_client[LEN_NOM];
    char salle[LEN_NOM];
    char date[LEN_DATE];
    int  debut, fin, personnes;
    struct Attente *suivant;
} Attente;

typedef struct { Attente *tete, *queue; int taille; } FileAttente;

static Salle       *g_salles = NULL;      /* tête de la liste des salles        */
static Reservation *g_res = NULL;         /* tête de la liste des réservations  */
static Reservation *g_res_fin = NULL;     /* queue : ajout en O(1)              */
static FileAttente  g_attente = { NULL, NULL, 0 };
static int g_prochain_id = 1, g_prochain_att = 1;




/* ---------------------------------------------------------------------
 *  Utilitaires : tampon dynamique, texte, dates, heures
 * --------------------------------------------------------------------- */
typedef struct { char *d; size_t len, cap; } Buf;

static void buf_init(Buf *b) { b->cap = 1024; b->len = 0; b->d = malloc(b->cap); b->d[0] = '\0'; }
static void buf_reserve(Buf *b, size_t extra) {
    if (b->len + extra + 1 > b->cap) {
        while (b->len + extra + 1 > b->cap) b->cap *= 2;
        b->d = realloc(b->d, b->cap);
    }
}
static void buf_puts(Buf *b, const char *s) {
    size_t l = strlen(s); buf_reserve(b, l); memcpy(b->d + b->len, s, l + 1); b->len += l;
}
static void buf_printf(Buf *b, const char *fmt, ...) {
    va_list ap, ap2; va_start(ap, fmt); va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap); va_end(ap);
    if (n < 0) { va_end(ap2); return; }
    buf_reserve(b, (size_t)n); vsnprintf(b->d + b->len, (size_t)n + 1, fmt, ap2); va_end(ap2);
    b->len += (size_t)n;
}
static void buf_json(Buf *b, const char *s) {
    buf_puts(b, "\"");
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
            case '"':  buf_puts(b, "\\\""); break;
            case '\\': buf_puts(b, "\\\\"); break;
            case '\n': buf_puts(b, "\\n");  break;
            case '\t': buf_puts(b, "\\t");  break;
            case '\r': break;
            default:
                if (c < 0x20) buf_printf(b, "\\u%04x", c);
                else { buf_reserve(b, 1); b->d[b->len++] = (char)c; b->d[b->len] = '\0'; }
        }
    }
    buf_puts(b, "\"");
}

/* Remplace les caractères qui casseraient le format fichier ('|', retours ligne) */
static void nettoyer(char *s) {
    for (; *s; s++) if (*s == '|' || *s == '\n' || *s == '\r' || *s == '\t') *s = ' ';
}
static void trim(char *s) {
    size_t n = strlen(s), i = 0;
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    while (s[i] && isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, strlen(s + i) + 1);
}
static void copier(char *dst, size_t n, const char *src) {
    snprintf(dst, n, "%s", src); nettoyer(dst); trim(dst);
}
static double arrondi2(double x) { return (double)((long)(x * 100.0 + 0.5)) / 100.0; }

static int parse_heure(const char *s) {          /* "HH:MM" -> minutes, -1 si invalide */
    int h, m; char c;
    if (sscanf(s, "%d:%d%c", &h, &m, &c) != 2) return -1;
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}
static void fmt_heure(int min, char *out) { snprintf(out, 8, "%02d:%02d", (min / 60) % 24, min % 60); }
static void fmt_duree(int min, char *out, size_t n) { snprintf(out, n, "%dh%02d", min / 60, min % 60); }

static int date_valide(const char *s) {
    int y, m, d; char c;
    if (strlen(s) != 10) return 0;
    if (sscanf(s, "%4d-%2d-%2d%c", &y, &m, &d, &c) != 3) return 0;
    if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1) return 0;
    static const int jm[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    int max = jm[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) max = 29;
    return d <= max;
}






/* ---------------------------------------------------------------------
 *  Salles : liste chaînée
 * --------------------------------------------------------------------- */
static Salle *trouver_salle(const char *nom) {
    for (Salle *s = g_salles; s; s = s->suivant)
        if (strcmp(s->nom, nom) == 0) return s;
    return NULL;
}
static Salle *ajouter_salle(const char *nom, int cap, double tarif, const char *eq) {
    Salle *s = calloc(1, sizeof *s);
    copier(s->nom, sizeof s->nom, nom);
    s->capacite = cap; s->tarif_horaire = tarif;
    copier(s->equipements, sizeof s->equipements, eq);
    if (!g_salles) g_salles = s;
    else { Salle *p = g_salles; while (p->suivant) p = p->suivant; p->suivant = s; }
    return s;
}
static void retirer_salle(const char *nom) {
    Salle *prec = NULL;
    for (Salle *s = g_salles; s; prec = s, s = s->suivant)
        if (strcmp(s->nom, nom) == 0) {
            if (prec) prec->suivant = s->suivant; else g_salles = s->suivant;
            free(s); return;
        }
}







/* =====================================================================
 *  TÂCHE 6 - PERSISTANCE (fichiers texte, champs séparés par '|')
 *  On écrit dans un fichier .tmp puis rename() : l'écriture est atomique,
 *  un crash en cours de sauvegarde ne corrompt jamais le fichier existant.
 * ===================================================================== */
static void sauver_reservations(void) {
    FILE *f = fopen(FICHIER_RES ".tmp", "w"); if (!f) return;
    for (Reservation *r = g_res; r; r = r->suivant)
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%.2f|%s\n", r->id, r->nom_client, r->salle, r->date,
                r->debut, r->fin, r->personnes, r->tarif, r->statut == CONFIRMEE ? "confirmee" : "annulee");
    fclose(f); rename(FICHIER_RES ".tmp", FICHIER_RES);
}
static void sauver_attente(void) {
    FILE *f = fopen(FICHIER_ATT ".tmp", "w"); if (!f) return;
    for (Attente *a = g_attente.tete; a; a = a->suivant)      /* ordre FIFO conservé */
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d\n", a->id, a->nom_client, a->salle, a->date, a->debut, a->fin, a->personnes);
    fclose(f); rename(FICHIER_ATT ".tmp", FICHIER_ATT);
}
/* TÂCHE 3 - tarifs sauvegardés dans un fichier de configuration */
static void sauver_tarifs(void) {
    FILE *f = fopen(FICHIER_TARIFS ".tmp", "w"); if (!f) return;
    fprintf(f, "# nom|capacite|tarif_horaire(DA)|equipements\n");
    for (Salle *s = g_salles; s; s = s->suivant)
        fprintf(f, "%s|%d|%.2f|%s\n", s->nom, s->capacite, s->tarif_horaire, s->equipements);
    fclose(f); rename(FICHIER_TARIFS ".tmp", FICHIER_TARIFS);
}

static int decouper(char *ligne, char *champs[], int max) {
    int n = 0; champs[n++] = ligne;
    for (char *p = ligne; *p && n < max; p++) if (*p == '|') { *p = '\0'; champs[n++] = p + 1; }
    return n;
}
static void charger_tarifs(void) {
    FILE *f = fopen(FICHIER_TARIFS, "r");
    if (!f) {   /* premier démarrage : salles d'exemple */
        ajouter_salle("Phone Booth", 2, 500.0, "Prise, Wi-Fi, Isolation phonique");
        ajouter_salle("Salle Atlas", 6, 1500.0, "Écran 4K, Wi-Fi, Tableau blanc");
        ajouter_salle("Salle Horizon", 10, 2500.0, "Projecteur, Visioconférence, Tableau blanc");
        ajouter_salle("Auditorium Everest", 24, 5000.0, "Scène, Micros, Projecteur, Visioconférence");
        sauver_tarifs(); return;
    }
    char ligne[512], *c[4];
    while (fgets(ligne, sizeof ligne, f)) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (ligne[0] == '#' || ligne[0] == '\0') continue;
        int n = decouper(ligne, c, 4);
        if (n >= 3) ajouter_salle(c[0], atoi(c[1]), atof(c[2]), n == 4 ? c[3] : "");
    }
    fclose(f);
}
static void ajouter_reservation_liste(Reservation *r) {      /* ajout en queue O(1) */
    r->suivant = NULL;
    if (!g_res) g_res = g_res_fin = r; else { g_res_fin->suivant = r; g_res_fin = r; }
}
static void charger_reservations(void) {
    FILE *f = fopen(FICHIER_RES, "r"); if (!f) return;
    char ligne[1024], *c[9];
    while (fgets(ligne, sizeof ligne, f)) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (decouper(ligne, c, 9) < 9) continue;
        Reservation *r = calloc(1, sizeof *r);
        r->id = atoi(c[0]); copier(r->nom_client, sizeof r->nom_client, c[1]);
        copier(r->salle, sizeof r->salle, c[2]); snprintf(r->date, sizeof r->date, "%s", c[3]);
        r->debut = atoi(c[4]); r->fin = atoi(c[5]); r->personnes = atoi(c[6]);
        r->tarif = atof(c[7]); r->statut = strcmp(c[8], "annulee") == 0 ? ANNULEE : CONFIRMEE;
        ajouter_reservation_liste(r);
        if (r->id >= g_prochain_id) g_prochain_id = r->id + 1;
    }
    fclose(f);
}





/* =====================================================================
 *  TÂCHE 7 - LISTE D'ATTENTE = FILE (FIFO) en liste chaînée
 *  enfiler : ajout à la QUEUE (O(1)) ; le premier arrivé est servi le premier.
 * ===================================================================== */
static void file_enfiler(FileAttente *f, Attente *a) {
    a->suivant = NULL;
    if (!f->queue) f->tete = f->queue = a; else { f->queue->suivant = a; f->queue = a; }
    f->taille++;
}
static Attente *file_detacher(FileAttente *f, int id) {   /* retire un maillon quelconque */
    Attente *prec = NULL;
    for (Attente *a = f->tete; a; prec = a, a = a->suivant)
        if (a->id == id) {
            if (prec) prec->suivant = a->suivant; else f->tete = a->suivant;
            if (f->queue == a) f->queue = prec;
            f->taille--; a->suivant = NULL; return a;
        }
    return NULL;
}
static void charger_attente(void) {
    FILE *f = fopen(FICHIER_ATT, "r"); if (!f) return;
    char ligne[1024], *c[7];
    while (fgets(ligne, sizeof ligne, f)) {
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (decouper(ligne, c, 7) < 7) continue;
        Attente *a = calloc(1, sizeof *a);
        a->id = atoi(c[0]); copier(a->nom_client, sizeof a->nom_client, c[1]);
        copier(a->salle, sizeof a->salle, c[2]); snprintf(a->date, sizeof a->date, "%s", c[3]);
        a->debut = atoi(c[4]); a->fin = atoi(c[5]); a->personnes = atoi(c[6]);
        file_enfiler(&g_attente, a);
        if (a->id >= g_prochain_att) g_prochain_att = a->id + 1;
    }
    fclose(f);
}






/* =====================================================================
 *  TÂCHE 4 - FACTURES : un fichier texte par facture (factures/facture_00001.txt)
 * ===================================================================== */
static void chemin_facture(int id, char *out, size_t n) { snprintf(out, n, DIR_FACTURES "/facture_%05d.txt", id); }

static void generer_facture(const Reservation *r) {
    char chemin[128], hd[8], hf[8], dur[16], emis[16];
    chemin_facture(r->id, chemin, sizeof chemin);
    FILE *f = fopen(chemin, "w"); if (!f) return;
    fmt_heure(r->debut, hd); fmt_heure(r->fin, hf); fmt_duree(r->fin - r->debut, dur, sizeof dur);
    time_t t = time(NULL); strftime(emis, sizeof emis, "%Y-%m-%d", localtime(&t));
    Salle *s = trouver_salle(r->salle);
    double ht = r->tarif, tva = arrondi2(ht * TAUX_TVA), ttc = arrondi2(ht + tva);
    fprintf(f, "==============================================\n");
    fprintf(f, "            FACTURE N° F-%05d\n", r->id);
    fprintf(f, "==============================================\n");
    fprintf(f, "Date d'émission : %s\n\n", emis);
    fprintf(f, "Client          : %s\n", r->nom_client);
    fprintf(f, "Salle           : %s\n", r->salle);
    fprintf(f, "Date            : %s\n", r->date);
    fprintf(f, "Horaire         : %s - %s\n", hd, hf);
    fprintf(f, "Durée           : %s\n", dur);
    fprintf(f, "Participants    : %d\n", r->personnes);
    if (s) fprintf(f, "Tarif horaire   : %.2f DA\n", s->tarif_horaire);
    fprintf(f, "----------------------------------------------\n");
    fprintf(f, "Montant HT      : %.2f DA\n", ht);
    fprintf(f, "TVA (%.0f%%)       : %.2f DA\n", TAUX_TVA * 100, tva);
    fprintf(f, "MONTANT TTC     : %.2f DA\n", ttc);
    fprintf(f, "==============================================\n");
    fprintf(f, "Merci de votre confiance - MeetSpace\n");
    fclose(f);
}






/* =====================================================================
 *  TÂCHE 2 - SYSTÈME DE RÉSERVATION
 *  Deux plages [d1,f1[ et [d2,f2[ se chevauchent  <=>  d1 < f2 ET f1 > d2.
 *  Les réservations bout à bout (fin = début suivant) restent autorisées.
 *  Le parcours de la liste chaînée est O(n).
 * ===================================================================== */
static Reservation *chercher_conflit(const char *salle, const char *date, int debut, int fin, int ignore_id) {
    for (Reservation *r = g_res; r; r = r->suivant) {
        if (r->statut != CONFIRMEE || r->id == ignore_id) continue;
        if (strcmp(r->salle, salle) != 0 || strcmp(r->date, date) != 0) continue;
        if (debut < r->fin && fin > r->debut) return r;
    }
    return NULL;
}
static double calculer_tarif(const Salle *s, int debut, int fin) {   /* tarif_horaire x durée */
    return arrondi2(s->tarif_horaire * (fin - debut) / 60.0);
}

typedef enum { RES_OK = 0, RES_SALLE, RES_CONFLIT, RES_CAPACITE } Resultat;

static Resultat tenter_reservation(const char *client, const char *salle, const char *date, int debut,
                                   int fin, int pers, Reservation **out, char *msg, size_t n) {
    Salle *s = trouver_salle(salle);
    if (!s) { snprintf(msg, n, "Salle inconnue : %s.", salle); return RES_SALLE; }
    /* 1) disponibilité d'abord */
    Reservation *c = chercher_conflit(salle, date, debut, fin, 0);
    if (c) {
        char a[8], b[8]; fmt_heure(c->debut, a); fmt_heure(c->fin, b);
        snprintf(msg, n, "%s est déjà réservée le %s de %s à %s.", salle, date, a, b);
        return RES_CONFLIT;
    }
    /* 2) capacité */
    if (pers > s->capacite) {
        snprintf(msg, n, "Capacité insuffisante : %s accueille %d personnes maximum (%d demandées).",
                 salle, s->capacite, pers);
        return RES_CAPACITE;
    }
    /* 3) création + calcul automatique du tarif */
    Reservation *r = calloc(1, sizeof *r);
    r->id = g_prochain_id++;
    copier(r->nom_client, sizeof r->nom_client, client); copier(r->salle, sizeof r->salle, salle);
    snprintf(r->date, sizeof r->date, "%.10s", date);
    r->debut = debut; r->fin = fin; r->personnes = pers;
    r->tarif = calculer_tarif(s, debut, fin); r->statut = CONFIRMEE;
    ajouter_reservation_liste(r);
    generer_facture(r);                 /* facture créée automatiquement */
    if (out) *out = r;
    return RES_OK;
}

/* Après une annulation : on parcourt la FILE dans l'ordre d'arrivée et on
 * promeut automatiquement toute demande devenue possible. */
static int traiter_attente(Buf *noms) {
    int promues = 0; Attente *prec = NULL, *a = g_attente.tete; char msg[200];
    while (a) {
        Attente *suiv = a->suivant; Reservation *r = NULL;
        if (tenter_reservation(a->nom_client, a->salle, a->date, a->debut, a->fin, a->personnes, &r, msg, sizeof msg) == RES_OK) {
            if (noms) {
                char tmp[160]; snprintf(tmp, sizeof tmp, "%s (%s, %s)", a->nom_client, a->salle, a->date);
                if (promues) buf_puts(noms, ",");
                buf_json(noms, tmp);
            }
            if (prec) prec->suivant = suiv; else g_attente.tete = suiv;
            if (g_attente.queue == a) g_attente.queue = prec;
            g_attente.taille--; free(a); promues++;
        } else prec = a;
        a = suiv;
    }
    return promues;
}

static Reservation *trouver_reservation(int id) {
    for (Reservation *r = g_res; r; r = r->suivant) if (r->id == id) return r;
    return NULL;
}





/* =====================================================================
 *  TÂCHE 5 - STATISTIQUES : ARBRE BINAIRE DE RECHERCHE (clé = texte)
 *  Un ABR par axe d'analyse (par salle, par mois). Insertion : si la clé
 *  existe on cumule (nb, CA), sinon on crée un nœud. Le parcours INFIXE
 *  donne les clés triées (salles A->Z, mois chronologiques).
 *  Les salles populaires : on copie les nœuds dans un tableau puis qsort.
 * ===================================================================== */
typedef struct Noeud {
    char cle[LEN_NOM]; int nb; double ca;
    struct Noeud *gauche, *droite;
} Noeud;

static Noeud *abr_inserer(Noeud *racine, const char *cle, int nb, double ca) {
    if (!racine) {
        Noeud *n = calloc(1, sizeof *n); snprintf(n->cle, sizeof n->cle, "%s", cle);
        n->nb = nb; n->ca = ca; return n;
    }
    int c = strcmp(cle, racine->cle);
    if (c < 0) racine->gauche = abr_inserer(racine->gauche, cle, nb, ca);
    else if (c > 0) racine->droite = abr_inserer(racine->droite, cle, nb, ca);
    else { racine->nb += nb; racine->ca += ca; }
    return racine;
}
static void abr_json(Noeud *n, Buf *b, const char *champ, int *premier) {   /* parcours infixe */
    if (!n) return;
    abr_json(n->gauche, b, champ, premier);
    if (!*premier) buf_puts(b, ",");
    *premier = 0;
    buf_printf(b, "{\"%s\":", champ); buf_json(b, n->cle);
    buf_printf(b, ",\"nb\":%d,\"ca\":%.2f}", n->nb, n->ca);
    abr_json(n->droite, b, champ, premier);
}
static void abr_collecter(Noeud *n, Noeud **tab, int *k) {
    if (!n) return;
    abr_collecter(n->gauche, tab, k); tab[(*k)++] = n; abr_collecter(n->droite, tab, k);
}
static int abr_compter(Noeud *n) { return n ? 1 + abr_compter(n->gauche) + abr_compter(n->droite) : 0; }
static void abr_liberer(Noeud *n) { if (n) { abr_liberer(n->gauche); abr_liberer(n->droite); free(n); } }
static int cmp_populaires(const void *a, const void *b) {
    const Noeud *x = *(Noeud *const *)a, *y = *(Noeud *const *)b;
    if (y->nb != x->nb) return y->nb - x->nb;
    return (y->ca > x->ca) - (y->ca < x->ca);
}




/* =====================================================================
 *  COUCHE HTTP : décodage des paramètres + API JSON
 * ===================================================================== */
static void url_decode(const char *src, size_t len, char *dst, size_t n) {
    size_t j = 0;
    for (size_t i = 0; i < len && j + 1 < n; i++) {
        if (src[i] == '+') dst[j++] = ' ';
        else if (src[i] == '%' && i + 2 < len && isxdigit((unsigned char)src[i+1]) && isxdigit((unsigned char)src[i+2])) {
            char h[3] = { src[i+1], src[i+2], 0 }; dst[j++] = (char)strtol(h, NULL, 16); i += 2;
        } else dst[j++] = src[i];
    }
    dst[j] = '\0';
}
static int param(const char *data, const char *key, char *out, size_t n) {
    size_t kl = strlen(key); const char *p = data; out[0] = '\0';
    while (p && *p) {
        const char *eq = strchr(p, '='), *amp = strchr(p, '&');
        if (!eq || (amp && amp < eq)) { p = amp ? amp + 1 : NULL; continue; }
        if ((size_t)(eq - p) == kl && strncmp(p, key, kl) == 0) {
            size_t vl = amp ? (size_t)(amp - eq - 1) : strlen(eq + 1);
            url_decode(eq + 1, vl, out, n); return 1;
        }
        p = amp ? amp + 1 : NULL;
    }
    return 0;
}
static void param_txt(const char *data, const char *key, char *out, size_t n) {
    param(data, key, out, n); nettoyer(out); trim(out);
}

static int rep_erreur(Buf *b, int status, const char *code, const char *msg) {
    buf_printf(b, "{\"ok\":false,\"code\":\"%s\",\"erreur\":", code); buf_json(b, msg); buf_puts(b, "}");
    return status;
}
static void json_salle(Buf *b, const Salle *s) {
    buf_puts(b, "{\"nom\":"); buf_json(b, s->nom);
    buf_printf(b, ",\"capacite\":%d,\"tarif_horaire\":%.2f,\"equipements\":", s->capacite, s->tarif_horaire);
    buf_json(b, s->equipements); buf_puts(b, "}");
}
static void json_reservation(Buf *b, const Reservation *r) {
    char hd[8], hf[8]; fmt_heure(r->debut, hd); fmt_heure(r->fin, hf);
    buf_printf(b, "{\"id\":%d,\"nom_client\":", r->id); buf_json(b, r->nom_client);
    buf_puts(b, ",\"salle\":"); buf_json(b, r->salle);
    buf_printf(b, ",\"date\":\"%s\",\"heure_debut\":\"%s\",\"heure_fin\":\"%s\",\"duree\":%.2f,\"nombre_personnes\":%d,\"tarif\":%.2f,\"statut\":\"%s\"}",
               r->date, hd, hf, (r->fin - r->debut) / 60.0, r->personnes, r->tarif,
               r->statut == CONFIRMEE ? "confirmee" : "annulee");
}
static void json_attente(Buf *b, const Attente *a, int position) {
    char hd[8], hf[8]; fmt_heure(a->debut, hd); fmt_heure(a->fin, hf);
    buf_printf(b, "{\"id\":%d,\"position\":%d,\"nom_client\":", a->id, position); buf_json(b, a->nom_client);
    buf_puts(b, ",\"salle\":"); buf_json(b, a->salle);
    buf_printf(b, ",\"date\":\"%s\",\"heure_debut\":\"%s\",\"heure_fin\":\"%s\",\"nombre_personnes\":%d}", a->date, hd, hf, a->personnes);
}

/* ---- Salles & tarifs ---- */
static int h_salles_get(Buf *b) {
    buf_puts(b, "[");
    for (Salle *s = g_salles; s; s = s->suivant) { if (s != g_salles) buf_puts(b, ","); json_salle(b, s); }
    buf_puts(b, "]"); return 200;
}
static int h_salles_post(Buf *b, const char *p) {
    char nom[LEN_NOM], cap[16], tar[32], eq[LEN_EQ];
    param_txt(p, "nom", nom, sizeof nom); param_txt(p, "capacite", cap, sizeof cap);
    param_txt(p, "tarif_horaire", tar, sizeof tar); param_txt(p, "equipements", eq, sizeof eq);
    int capacite = atoi(cap); double tarif = atof(tar);
    if (!nom[0]) return rep_erreur(b, 400, "donnees", "Le nom de la salle est obligatoire.");
    if (capacite < 1 || capacite > 1000) return rep_erreur(b, 400, "donnees", "Capacité invalide (1 à 1000).");
    if (tarif < 0 || tarif > 100000) return rep_erreur(b, 400, "donnees", "Tarif horaire invalide.");
    Salle *s = trouver_salle(nom);
    if (s) { s->capacite = capacite; s->tarif_horaire = tarif; copier(s->equipements, sizeof s->equipements, eq); }
    else s = ajouter_salle(nom, capacite, tarif, eq);
    sauver_tarifs();
    buf_puts(b, "{\"ok\":true,\"salle\":"); json_salle(b, s); buf_puts(b, "}"); return 200;
}
static int h_salles_suppr(Buf *b, const char *p) {
    char nom[LEN_NOM]; param_txt(p, "nom", nom, sizeof nom);
    if (!trouver_salle(nom)) return rep_erreur(b, 404, "salle", "Salle introuvable.");
    for (Reservation *r = g_res; r; r = r->suivant)
        if (r->statut == CONFIRMEE && strcmp(r->salle, nom) == 0)
            return rep_erreur(b, 409, "utilisee", "Impossible : cette salle a des réservations confirmées. Annulez-les d'abord.");
    int ch;   /* on retire aussi les demandes en attente pour cette salle */
    do { ch = 0;
        for (Attente *a = g_attente.tete; a; a = a->suivant)
            if (strcmp(a->salle, nom) == 0) { free(file_detacher(&g_attente, a->id)); ch = 1; break; }
    } while (ch);
    retirer_salle(nom); sauver_tarifs(); sauver_attente();
    buf_puts(b, "{\"ok\":true}"); return 200;
}

/* ---- Réservations ---- */
static int h_res_get(Buf *b) {
    buf_puts(b, "[");
    for (Reservation *r = g_res; r; r = r->suivant) { if (r != g_res) buf_puts(b, ","); json_reservation(b, r); }
    buf_puts(b, "]"); return 200;
}
static int h_res_post(Buf *b, const char *p) {
    char client[LEN_NOM], salle[LEN_NOM], date[32], sd[16], sf[16], sp[16], sa[8], msg[256];
    param_txt(p, "nom_client", client, sizeof client); param_txt(p, "salle", salle, sizeof salle);
    param_txt(p, "date", date, sizeof date); param_txt(p, "heure_debut", sd, sizeof sd);
    param_txt(p, "heure_fin", sf, sizeof sf); param_txt(p, "nombre_personnes", sp, sizeof sp);
    param_txt(p, "attente", sa, sizeof sa);
    int debut = parse_heure(sd), fin = parse_heure(sf), pers = atoi(sp);
    if (!client[0]) return rep_erreur(b, 400, "donnees", "Le nom du client est obligatoire.");
    if (!date_valide(date)) return rep_erreur(b, 400, "donnees", "Date invalide (format AAAA-MM-JJ).");
    if (debut < 0 || fin < 0) return rep_erreur(b, 400, "donnees", "Heures invalides (format HH:MM).");
    if (fin <= debut) return rep_erreur(b, 400, "donnees", "L'heure de fin doit être après l'heure de début.");
    if (pers < 1) return rep_erreur(b, 400, "donnees", "Le nombre de personnes doit être au moins 1.");

    Reservation *r = NULL;
    Resultat res = tenter_reservation(client, salle, date, debut, fin, pers, &r, msg, sizeof msg);
    if (res == RES_OK) {
        sauver_reservations();
        buf_puts(b, "{\"ok\":true,\"attente\":false,\"reservation\":"); json_reservation(b, r); buf_puts(b, "}");
        return 201;
    }
    if (res == RES_CONFLIT && sa[0] == '1') {            /* TÂCHE 7 : mise en file d'attente */
        Salle *s = trouver_salle(salle);
        if (pers > s->capacite) {
            snprintf(msg, sizeof msg, "Capacité insuffisante : %s accueille %d personnes maximum.", salle, s->capacite);
            return rep_erreur(b, 422, "capacite", msg);
        }
        Attente *a = calloc(1, sizeof *a);
        a->id = g_prochain_att++; copier(a->nom_client, sizeof a->nom_client, client);
        copier(a->salle, sizeof a->salle, salle); snprintf(a->date, sizeof a->date, "%.10s", date);
        a->debut = debut; a->fin = fin; a->personnes = pers;
        file_enfiler(&g_attente, a); sauver_attente();
        buf_printf(b, "{\"ok\":true,\"attente\":true,\"position\":%d}", g_attente.taille);
        return 202;
    }
    return rep_erreur(b, res == RES_CONFLIT ? 409 : res == RES_CAPACITE ? 422 : 404,
                      res == RES_CONFLIT ? "conflit" : res == RES_CAPACITE ? "capacite" : "salle", msg);
}
static int h_res_annuler(Buf *b, const char *p) {
    char sid[16]; param_txt(p, "id", sid, sizeof sid);
    Reservation *r = trouver_reservation(atoi(sid));
    if (!r) return rep_erreur(b, 404, "introuvable", "Réservation introuvable.");
    if (r->statut == ANNULEE) return rep_erreur(b, 409, "deja", "Cette réservation est déjà annulée.");
    r->statut = ANNULEE;
    char chemin[128]; chemin_facture(r->id, chemin, sizeof chemin); remove(chemin);
    Buf noms; buf_init(&noms);
    int promues = traiter_attente(&noms);
    sauver_reservations(); sauver_attente();
    buf_printf(b, "{\"ok\":true,\"promues\":%d,\"clients\":[%s]}", promues, noms.d);
    free(noms.d); return 200;
}

/* ---- Disponibilité (vérifiée avant toute réservation) ---- */
static int h_dispo(Buf *b, const char *q) {
    char salle[LEN_NOM], date[32], sd[16], sf[16], sp[16];
    param_txt(q, "salle", salle, sizeof salle); param_txt(q, "date", date, sizeof date);
    param_txt(q, "heure_debut", sd, sizeof sd); param_txt(q, "heure_fin", sf, sizeof sf);
    param_txt(q, "nombre_personnes", sp, sizeof sp);
    Salle *s = trouver_salle(salle);
    int debut = parse_heure(sd), fin = parse_heure(sf), pers = atoi(sp);
    if (!s) return rep_erreur(b, 404, "salle", "Salle inconnue.");
    if (!date_valide(date)) return rep_erreur(b, 400, "donnees", "Date invalide.");
    if (debut < 0 || fin <= debut) return rep_erreur(b, 400, "donnees", "Horaires invalides.");
    Reservation *c = chercher_conflit(salle, date, debut, fin, 0);
    buf_printf(b, "{\"ok\":true,\"disponible\":%s,\"capacite_ok\":%s,\"capacite\":%d,\"duree\":%.2f,\"cout\":%.2f,\"conflit\":",
               c ? "false" : "true", pers <= s->capacite ? "true" : "false", s->capacite,
               (fin - debut) / 60.0, calculer_tarif(s, debut, fin));
    if (c) {
        char a[8], e[8]; fmt_heure(c->debut, a); fmt_heure(c->fin, e);
        buf_puts(b, "{\"client\":"); buf_json(b, c->nom_client); buf_printf(b, ",\"debut\":\"%s\",\"fin\":\"%s\"}", a, e);
    } else buf_puts(b, "null");
    buf_puts(b, ",\"creneaux\":[");
    int first = 1;
    for (Reservation *r = g_res; r; r = r->suivant) {
        if (r->statut != CONFIRMEE || strcmp(r->salle, salle) || strcmp(r->date, date)) continue;
        char a[8], e[8]; fmt_heure(r->debut, a); fmt_heure(r->fin, e);
        if (!first) buf_puts(b, ",");
        first = 0;
        buf_printf(b, "{\"debut\":\"%s\",\"fin\":\"%s\",\"client\":", a, e); buf_json(b, r->nom_client); buf_puts(b, "}");
    }
    buf_puts(b, "],\"alternatives\":[");
    first = 1;
    for (Salle *o = g_salles; o; o = o->suivant) {       /* autres salles libres et assez grandes */
        if (o == s || o->capacite < pers || chercher_conflit(o->nom, date, debut, fin, 0)) continue;
        if (!first) buf_puts(b, ",");
        first = 0;
        buf_puts(b, "{\"nom\":"); buf_json(b, o->nom);
        buf_printf(b, ",\"capacite\":%d,\"cout\":%.2f}", o->capacite, calculer_tarif(o, debut, fin));
    }
    buf_puts(b, "]}"); return 200;
}

/* ---- Liste d'attente ---- */
static int h_attente_get(Buf *b) {
    buf_puts(b, "["); int pos = 1;
    for (Attente *a = g_attente.tete; a; a = a->suivant, pos++) { if (pos > 1) buf_puts(b, ","); json_attente(b, a, pos); }
    buf_puts(b, "]"); return 200;
}
static int h_attente_retirer(Buf *b, const char *p) {
    char sid[16]; param_txt(p, "id", sid, sizeof sid);
    Attente *a = file_detacher(&g_attente, atoi(sid));
    if (!a) return rep_erreur(b, 404, "introuvable", "Entrée introuvable.");
    free(a); sauver_attente(); buf_puts(b, "{\"ok\":true}"); return 200;
}

/* ---- Facture (lecture du fichier) ---- */
static int h_facture(Buf *b, const char *q, const char **ctype) {
    char sid[16], chemin[128]; param_txt(q, "id", sid, sizeof sid);
    Reservation *r = trouver_reservation(atoi(sid));
    if (!r || r->statut != CONFIRMEE) return rep_erreur(b, 404, "introuvable", "Aucune facture pour cette réservation.");
    chemin_facture(r->id, chemin, sizeof chemin);
    FILE *f = fopen(chemin, "r");
    if (!f) { generer_facture(r); f = fopen(chemin, "r"); }
    if (!f) return rep_erreur(b, 500, "fichier", "Facture illisible.");
    char tmp[1024]; size_t n;
    while ((n = fread(tmp, 1, sizeof tmp - 1, f)) > 0) { tmp[n] = '\0'; buf_puts(b, tmp); }
    fclose(f); *ctype = "text/plain; charset=utf-8"; return 200;
}

/* ---- TÂCHE 5 : statistiques (ABR) ---- */
static int h_stats(Buf *b) {
    Noeud *par_salle = NULL, *par_mois = NULL;
    double ca_total = 0; int nb_conf = 0, nb_ann = 0;
    for (Salle *s = g_salles; s; s = s->suivant) par_salle = abr_inserer(par_salle, s->nom, 0, 0.0);
    for (Reservation *r = g_res; r; r = r->suivant) {
        if (r->statut == ANNULEE) { nb_ann++; continue; }
        nb_conf++; ca_total += r->tarif;
        par_salle = abr_inserer(par_salle, r->salle, 1, r->tarif);
        char mois[8]; snprintf(mois, sizeof mois, "%.7s", r->date);
        par_mois = abr_inserer(par_mois, mois, 1, r->tarif);
    }
    buf_printf(b, "{\"ok\":true,\"ca_total\":%.2f,\"nb_reservations\":%d,\"nb_annulees\":%d,\"nb_attente\":%d,\"nb_salles\":%d,\"par_salle\":[",
               ca_total, nb_conf, nb_ann, g_attente.taille, abr_compter(par_salle));
    int premier = 1; abr_json(par_salle, b, "salle", &premier);
    buf_puts(b, "],\"par_mois\":["); premier = 1; abr_json(par_mois, b, "mois", &premier);
    buf_puts(b, "],\"populaires\":[");
    int k = 0, total = abr_compter(par_salle);
    Noeud **tab = malloc((size_t)(total ? total : 1) * sizeof *tab);
    abr_collecter(par_salle, tab, &k);
    qsort(tab, (size_t)k, sizeof *tab, cmp_populaires);
    for (int i = 0; i < k; i++) {
        if (i) buf_puts(b, ",");
        buf_puts(b, "{\"salle\":"); buf_json(b, tab[i]->cle);
        buf_printf(b, ",\"nb\":%d,\"ca\":%.2f}", tab[i]->nb, tab[i]->ca);
    }
    buf_puts(b, "]}");
    free(tab); abr_liberer(par_salle); abr_liberer(par_mois); return 200;
}



/* =====================================================================
 *  SERVEUR HTTP (sockets POSIX, une connexion à la fois)
 * ===================================================================== */
static const char *texte_statut(int s) {
    switch (s) { case 200: return "OK"; case 201: return "Created"; case 202: return "Accepted";
                 case 400: return "Bad Request"; case 404: return "Not Found"; case 409: return "Conflict";
                 case 422: return "Unprocessable Entity"; case 405: return "Method Not Allowed"; default: return "Internal Server Error"; }
}
static void envoyer_tout(int fd, const char *d, size_t n) {
    while (n > 0) { ssize_t w = send(fd, d, n, MSG_NOSIGNAL); if (w <= 0) return; d += w; n -= (size_t)w; }
}
static void repondre(int fd, int status, const char *ctype, const char *corps, size_t len) {
    char h[256];
    int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                     status, texte_statut(status), ctype, len);
    envoyer_tout(fd, h, (size_t)n); envoyer_tout(fd, corps, len);
}
static int servir_statique(int fd, const char *path) {
    const char *fichier = NULL, *ctype = NULL;
    if (!strcmp(path, "/") || !strcmp(path, "/index.html")) { fichier = DIR_WEB "/index.html"; ctype = "text/html; charset=utf-8"; }
    else if (!strcmp(path, "/style.css")) { fichier = DIR_WEB "/style.css"; ctype = "text/css; charset=utf-8"; }
    else if (!strcmp(path, "/app.js"))    { fichier = DIR_WEB "/app.js";    ctype = "application/javascript; charset=utf-8"; }
    else return 0;                        /* liste blanche : aucun accès arbitraire au disque */
    FILE *f = fopen(fichier, "rb");
    if (!f) { const char *m = "Fichier web introuvable (lancez le programme depuis le dossier du projet)."; repondre(fd, 404, "text/plain; charset=utf-8", m, strlen(m)); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *d = malloc((size_t)n + 1); size_t lu = fread(d, 1, (size_t)n, f); fclose(f);
    repondre(fd, 200, ctype, d, lu); free(d); return 1;
}

static void router(int fd, const char *m, const char *path, const char *query, const char *body) {
    int get = !strcmp(m, "GET"), post = !strcmp(m, "POST");
    if (get && servir_statique(fd, path)) return;
    Buf b; buf_init(&b);
    const char *ctype = "application/json; charset=utf-8"; int st = 404;
    const char *p = post ? body : query;
    if      (get  && !strcmp(path, "/api/salles"))               st = h_salles_get(&b);
    else if (post && !strcmp(path, "/api/salles"))               st = h_salles_post(&b, p);
    else if (post && !strcmp(path, "/api/salles/supprimer"))     st = h_salles_suppr(&b, p);
    else if (get  && !strcmp(path, "/api/reservations"))         st = h_res_get(&b);
    else if (post && !strcmp(path, "/api/reservations"))         st = h_res_post(&b, p);
    else if (post && !strcmp(path, "/api/reservations/annuler")) st = h_res_annuler(&b, p);
    else if (get  && !strcmp(path, "/api/disponibilite"))        st = h_dispo(&b, p);
    else if (get  && !strcmp(path, "/api/attente"))              st = h_attente_get(&b);
    else if (post && !strcmp(path, "/api/attente/retirer"))      st = h_attente_retirer(&b, p);
    else if (get  && !strcmp(path, "/api/facture"))              st = h_facture(&b, p, &ctype);
    else if (get  && !strcmp(path, "/api/stats"))                st = h_stats(&b);
    else if (!get && !post) st = rep_erreur(&b, 405, "methode", "Méthode non autorisée.");
    else st = rep_erreur(&b, 404, "route", "Route inconnue.");
    repondre(fd, st, ctype, b.d, b.len); free(b.d);
}

static void servir_client(int fd) {
    struct timeval tv = { 5, 0 }; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    char *req = malloc(MAX_REQ + 1); size_t total = 0, hdr_end = 0, clen = 0; int ok = 0;
    while (total < MAX_REQ) {
        ssize_t r = recv(fd, req + total, MAX_REQ - total, 0);
        if (r <= 0) break;
        total += (size_t)r; req[total] = '\0';
        char *he = strstr(req, "\r\n\r\n");
        if (he) {
            hdr_end = (size_t)(he - req) + 4;
            char *cl = strcasestr(req, "Content-Length:");
            if (cl && cl < he) clen = strtoul(cl + 15, NULL, 10);
            if (total >= hdr_end + clen) { ok = 1; break; }
        }
    }
    if (ok) {
        char methode[8], cible[1024];
        if (sscanf(req, "%7s %1023s", methode, cible) == 2) {
            char *q = strchr(cible, '?'); const char *query = "";
            if (q) { *q = '\0'; query = q + 1; }
            char *body = req + hdr_end; body[clen] = '\0';
            router(fd, methode, cible, query, body);
        }
    }
    free(req); close(fd);
}

int main(int argc, char **argv) {
    int port = argc > 1 ? atoi(argv[1]) : 8080;
    const char *hote = argc > 2 ? argv[2] : "127.0.0.1";
    signal(SIGPIPE, SIG_IGN);
    mkdir(DIR_DATA, 0755); mkdir(DIR_CONFIG, 0755); mkdir(DIR_FACTURES, 0755);

    charger_tarifs();          /* T3 */
    charger_reservations();    /* T6 : chargement au démarrage */
    charger_attente();         /* T7 */

    int srv = socket(AF_INET, SOCK_STREAM, 0), on = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    struct sockaddr_in adr = { 0 };
    adr.sin_family = AF_INET; adr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, hote, &adr.sin_addr) != 1) { fprintf(stderr, "Hôte invalide : %s\n", hote); return 1; }
    if (bind(srv, (struct sockaddr *)&adr, sizeof adr) < 0 || listen(srv, 16) < 0) { perror("bind/listen"); return 1; }

    int nb = 0; for (Reservation *r = g_res; r; r = r->suivant) nb++;
    printf("MeetSpace démarré : http://%s:%d  (%d réservation(s) chargée(s), %d en attente)\n", hote, port, nb, g_attente.taille);
    fflush(stdout);
    for (;;) {
        int fd = accept(srv, NULL, NULL);
        if (fd < 0) { if (errno == EINTR) continue; break; }
        servir_client(fd);
    }
    return 0;
}