#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>




#define MAX_SALLES        20
#define MAX_RESERVATIONS  1000

typedef struct {
    char   nom[50];
    int    capacite;
    double tarif_horaire;
    char   equipements[100];     /* ex : "projecteur, tableau blanc" */
} Salle;

typedef enum { CONFIRMEE = 0, ANNULEE = 1 } Statut;

typedef struct {
    int    id;
    char   nom_client[50];
    char   salle[50];
    char   date[11];             /* AAAA-MM-JJ */
    int    heure_debut;          /* minutes depuis minuit (ex : 10h30 = 630) */
    int    heure_fin;            /* minutes depuis minuit */
    int    nombre_personnes;
    double tarif;                /* coût total, calculé à la réservation */
    Statut statut;
} Reservation;

static Salle       salles[MAX_SALLES];
static int         nb_salles = 0;
static Reservation reservations[MAX_RESERVATIONS];
static int         nb_reservations = 0;







typedef enum {
    RES_OK, ERR_SALLE_INCONNUE, ERR_DATE, ERR_HORAIRE,
    ERR_CAPACITE, ERR_CONFLIT, ERR_BASE_PLEINE
} CodeResultat;

/* Retourne l'id de la réservation en conflit, ou 0 si la salle est libre.
 * Deux créneaux se chevauchent si debut < fin_existante ET fin > debut_existant
 * (deux créneaux qui se touchent, ex. 10:00-11:00 puis 11:00-12:00, sont acceptés). */
int verifier_disponibilite(const char *salle, const char *date, int debut, int fin) {
    for (int i = 0; i < nb_reservations; i++) {
        const Reservation *r = &reservations[i];
        if (r->statut == ANNULEE) continue;
        if (!egal_ignore_casse(r->salle, salle) || strcmp(r->date, date) != 0) continue;
        if (debut < r->heure_fin && fin > r->heure_debut) return r->id;
    }
    return 0;
}

double calculer_tarif(const Salle *s, int debut, int fin) {
    return s->tarif_horaire * ((fin - debut) / 60.0);    /* tarif_horaire x durée */
}

CodeResultat creer_reservation(const char *client, const char *nom_salle, const char *date,
                               int debut, int fin, int personnes, int *id_out, int *conflit_out) {
    Salle *s = trouver_salle(nom_salle);
    if (!s) return ERR_SALLE_INCONNUE;
    if (!date_valide(date)) return ERR_DATE;
    if (debut < 0 || fin < 0 || fin <= debut) return ERR_HORAIRE;
    if (personnes < 1 || personnes > s->capacite) return ERR_CAPACITE;       /* capacité */
    int conflit = verifier_disponibilite(s->nom, date, debut, fin);           /* disponibilité */
    if (conflit) { *conflit_out = conflit; return ERR_CONFLIT; }
    if (nb_reservations >= MAX_RESERVATIONS) return ERR_BASE_PLEINE;

    Reservation *r = &reservations[nb_reservations++];
    r->id = prochain_id();
    snprintf(r->nom_client, sizeof r->nom_client, "%s", client);
    snprintf(r->salle, sizeof r->salle, "%s", s->nom);
    snprintf(r->date, sizeof r->date, "%s", date);
    r->heure_debut = debut;
    r->heure_fin = fin;
    r->nombre_personnes = personnes;
    r->tarif = calculer_tarif(s, debut, fin);
    r->statut = CONFIRMEE;
    *id_out = r->id;
    sauvegarder_reservations();
    return RES_OK;
}

int annuler_reservation(int id) {
    Reservation *r = trouver_reservation(id);
    if (!r || r->statut == ANNULEE) return 0;
    r->statut = ANNULEE;
    sauvegarder_reservations();
    return 1;
}






#define FICHIER_CONFIG "salles.cfg"

/* Format d'une ligne : nom;capacite;tarif_horaire;equipements */
void sauvegarder_salles(void) {
    FILE *f = fopen(FICHIER_CONFIG, "w");
    if (!f) { perror("Ecriture configuration"); return; }
    fprintf(f, "# nom;capacite;tarif_horaire;equipements\n");
    for (int i = 0; i < nb_salles; i++)
        fprintf(f, "%s;%d;%.2f;%s\n", salles[i].nom, salles[i].capacite,
                salles[i].tarif_horaire, salles[i].equipements);
    fclose(f);
}

static void ajouter_salle(const char *nom, int cap, double tarif, const char *equip) {
    if (nb_salles >= MAX_SALLES) return;
    Salle *s = &salles[nb_salles++];
    snprintf(s->nom, sizeof s->nom, "%s", nom);
    s->capacite = cap;
    s->tarif_horaire = tarif;
    snprintf(s->equipements, sizeof s->equipements, "%s", equip);
}

void charger_salles(void) {
    FILE *f = fopen(FICHIER_CONFIG, "r");
    if (!f) {   /* configuration par défaut : un tarif différent par salle */
        ajouter_salle("Atlas",   4,  15.0, "ecran, wifi");
        ajouter_salle("Cedre",   8,  25.0, "projecteur, tableau blanc, wifi");
        ajouter_salle("Olivier", 20, 60.0, "projecteur, sono, visioconference, wifi");
        sauvegarder_salles();
        printf("(Configuration par defaut creee : %s)\n", FICHIER_CONFIG);
        return;
    }
    char ligne[256];
    while (fgets(ligne, sizeof ligne, f)) {
        if (ligne[0] == '#' || ligne[0] == '\n') continue;
        ligne[strcspn(ligne, "\r\n")] = '\0';
        char nom[50], equip[100] = "";
        int cap; double tarif;
        if (sscanf(ligne, "%49[^;];%d;%lf;%99[^\n]", nom, &cap, &tarif, equip) >= 3)
            ajouter_salle(nom, cap, tarif, equip);
    }
    fclose(f);
}

/* Calcul automatique du coût total : tarif_horaire x durée en heures */
double calculer_tarif(const Salle *s, int debut, int fin) {
    return s->tarif_horaire * ((fin - debut) / 60.0);
}

/* Modifier le tarif d'une salle et le sauvegarder dans le fichier de configuration */
int modifier_tarif_salle(const char *nom, double nouveau_tarif) {
    Salle *s = trouver_salle(nom);
    if (!s || nouveau_tarif <= 0) return 0;
    s->tarif_horaire = nouveau_tarif;
    sauvegarder_salles();
    return 1;
}







static void fmt_duree(int minutes, char *buf, size_t n)
{
    if (minutes % 60) snprintf(buf, n, "%dh%02d", minutes / 60, minutes % 60);
    else snprintf(buf, n, "%dh", minutes / 60);
}

static int generer_facture(int id, char *chemin, size_t taille)
{
    Reservation *r = trouver_resa(id);
    if (!r) return echec("Réservation #%d introuvable", id);
    if (!r->actif) return echec("Impossible de facturer une réservation annulée");
    Salle *s = trouver_salle(r->salle);
    if (!s) return echec("Salle inconnue : « %s »", r->salle);

    snprintf(chemin, taille, "%s/facture_%05d.txt", dossier_factures, r->id);
    FILE *f = fopen(chemin, "w");
    if (!f) return echec("Impossible d'écrire %s", chemin);

    double ht = r->tarif, tva = arrondi(ht * cfg.tva), ttc = arrondi(ht + tva);
    double remise = remise_pour(r->fin - r->debut);
    char d[6], e[6], duree[16], jour[11];
    fmt_heure(r->debut, d); fmt_heure(r->fin, e);
    fmt_duree(r->fin - r->debut, duree, sizeof duree);
    time_t t = time(NULL);
    strftime(jour, sizeof jour, "%Y-%m-%d", localtime(&t));

    fprintf(f, "==============================================\n");
    fprintf(f, "  FACTURE N° F-%05d\n", r->id);
    fprintf(f, "  Émise le : %s\n", jour);
    fprintf(f, "==============================================\n");
    fprintf(f, "Client   : %s\n", r->nom_client);
    fprintf(f, "Salle    : %s\n", r->salle);
    fprintf(f, "Date     : %s (%s - %s)\n", r->date, d, e);
    fprintf(f, "Durée    : %s\n", duree);
    fprintf(f, "Personnes: %d\n", r->nombre_personnes);
    fprintf(f, "----------------------------------------------\n");
    fprintf(f, "Tarif horaire        : %10.2f %s\n", s->tarif_horaire, cfg.devise);
    if (remise > 0) fprintf(f, "Remise durée         : %9.0f %%\n", remise);
    fprintf(f, "Montant HT           : %10.2f %s\n", ht, cfg.devise);
    fprintf(f, "TVA (%.0f %%)           : %10.2f %s\n", cfg.tva * 100, tva, cfg.devise);
    fprintf(f, "MONTANT TTC          : %10.2f %s\n", ttc, cfg.devise);
    fprintf(f, "==============================================\n");
    if (fclose(f) != 0) return echec("Erreur d'écriture de %s", chemin);
    return 0;
}





typedef struct { const char *nom; int n; } Classement;
typedef struct { char mois[8]; int n; } Mois;

static double ca_salle(const char *nom)
{
    double ca = 0;
    for (int i = 0; i < nb_resa; i++)
        if (resa[i].actif && egal_ci(resa[i].salle, nom)) ca += resa[i].tarif;
    return arrondi(ca);
}

static int nb_resa_salle(const char *nom)
{
    int n = 0;
    for (int i = 0; i < nb_resa; i++)
        if (resa[i].actif && egal_ci(resa[i].salle, nom)) n++;
    return n;
}

static int reservations_par_mois(Mois out[], int max)
{
    int n = 0;
    for (int i = 0; i < nb_resa; i++) {
        if (!resa[i].actif) continue;
        char m[8];
        snprintf(m, sizeof m, "%.7s", resa[i].date);       /* "AAAA-MM" */
        int j = 0;
        while (j < n && strcmp(out[j].mois, m) != 0) j++;
        if (j == n) {
            if (n >= max) continue;
            snprintf(out[n].mois, sizeof out[n].mois, "%s", m);
            out[n++].n = 0;
        }
        out[j].n++;
    }
    for (int i = 1; i < n; i++) {                           /* tri chronologique */
        Mois x = out[i]; int j = i - 1;
        while (j >= 0 && strcmp(out[j].mois, x.mois) > 0) { out[j + 1] = out[j]; j--; }
        out[j + 1] = x;
    }
    return n;
}

static int cmp_classement(const void *a, const void *b)
{
    const Classement *x = a, *y = b;
    if (x->n != y->n) return y->n - x->n;
    return strcmp(x->nom, y->nom);
}

static int salles_populaires(Classement out[])
{
    for (int i = 0; i < cfg.nb_salles; i++) {
        out[i].nom = cfg.salles[i].nom;
        out[i].n = nb_resa_salle(cfg.salles[i].nom);
    }
    qsort(out, cfg.nb_salles, sizeof out[0], cmp_classement);
    return cfg.nb_salles;
}

/* heures réservées / heures ouvrables, sur les jours ayant au moins une réservation */
static double taux_occupation(const char *nom)
{
    int minutes = 0, jours = 0;
    for (int i = 0; i < nb_resa; i++) {
        if (!resa[i].actif || !egal_ci(resa[i].salle, nom)) continue;
        minutes += resa[i].fin - resa[i].debut;
        int vu = 0;
        for (int j = 0; j < i && !vu; j++)
            if (resa[j].actif && egal_ci(resa[j].salle, nom) && strcmp(resa[j].date, resa[i].date) == 0) vu = 1;
        if (!vu) jours++;
    }
    if (!jours) return 0;
    return 100.0 * minutes / ((cfg.fermeture - cfg.ouverture) * (double)jours);
}

static void afficher_stats(void)
{
    printf("\n=== STATISTIQUES D'UTILISATION ===\n\nChiffre d'affaires HT par salle :\n");
    double total = 0;
    for (int i = 0; i < cfg.nb_salles; i++) {
        double ca = ca_salle(cfg.salles[i].nom);
        total += ca;
        printf("  %-10s %10.2f %s\n", cfg.salles[i].nom, ca, cfg.devise);
    }
    printf("  %-10s %10.2f %s\n", "TOTAL", total, cfg.devise);

    printf("\nRéservations par mois :\n");
    static Mois mois[MAX_MOIS];
    int nm = reservations_par_mois(mois, MAX_MOIS);
    if (!nm) printf("  (aucune)\n");
    for (int i = 0; i < nm; i++) printf("  %s : %d\n", mois[i].mois, mois[i].n);

    printf("\nSalles les plus populaires :\n");
    Classement cl[MAX_SALLES];
    int nc = salles_populaires(cl);
    for (int i = 0; i < nc; i++) printf("  %d. %s - %d réservation(s)\n", i + 1, cl[i].nom, cl[i].n);

    printf("\nTaux d'occupation (jours réservés) :\n");
    for (int i = 0; i < cfg.nb_salles; i++)
        printf("  %-10s %5.1f %%\n", cfg.salles[i].nom, taux_occupation(cfg.salles[i].nom));
}





/* Format : première ligne  #NEXT;prochain_id
 *          puis id;client;salle;date;debut;fin;personnes;tarif;actif */
static int sauvegarder_reservations(void)
{
    char tmp[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", chemin_data);
    FILE *f = fopen(tmp, "w");
    if (!f) return echec("Impossible d'écrire %s", tmp);
    fprintf(f, "#NEXT;%d\n", prochain_id);
    for (int i = 0; i < nb_resa; i++) {
        const Reservation *r = &resa[i];
        char d[6], e[6];
        fmt_heure(r->debut, d); fmt_heure(r->fin, e);
        fprintf(f, "%d;%s;%s;%s;%s;%s;%d;%.2f;%d\n", r->id, r->nom_client, r->salle,
                r->date, d, e, r->nombre_personnes, r->tarif, r->actif);
    }
    if (fclose(f) != 0) { remove(tmp); return echec("Erreur d'écriture de %s", tmp); }
    /* remplacement du fichier (écriture "atomique") */
    if (rename(tmp, chemin_data) != 0) {
        remove(chemin_data);
        if (rename(tmp, chemin_data) != 0) return echec("Impossible de remplacer %s", chemin_data);
    }
    return 0;
}

static int charger_reservations(void)
{
    nb_resa = 0; prochain_id = 1;
    FILE *f = fopen(chemin_data, "r");
    if (!f) return 0;                       /* premier lancement : aucune donnée */

    char ligne[512];
    int no = 0, maxid = 0, next = 0;
    while (fgets(ligne, sizeof ligne, f)) {
        no++;
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (!*ligne) continue;
        if (strncmp(ligne, "#NEXT;", 6) == 0) { next = atoi(ligne + 6); continue; }
        if (ligne[0] == '#') continue;

        char *c[9];
        Reservation r;
        memset(&r, 0, sizeof r);
        if (split(ligne, c, 9) != 9 || nb_resa >= MAX_RESA) goto corrompu;
        r.id = atoi(c[0]);
        snprintf(r.nom_client, sizeof r.nom_client, "%s", c[1]);
        snprintf(r.salle, sizeof r.salle, "%s", c[2]);
        if (!parse_date(c[3])) goto corrompu;
        snprintf(r.date, sizeof r.date, "%s", c[3]);
        if (!parse_heure(c[4], &r.debut) || !parse_heure(c[5], &r.fin) || r.fin <= r.debut) goto corrompu;
        r.nombre_personnes = atoi(c[6]);
        r.tarif = atof(c[7]);
        r.actif = atoi(c[8]) != 0;
        if (r.id <= 0 || r.nombre_personnes <= 0) goto corrompu;
        resa[nb_resa++] = r;
        if (r.id > maxid) maxid = r.id;
    }
    fclose(f);
    prochain_id = next > maxid ? next : maxid + 1;
    return 0;

corrompu:
    fclose(f);
    nb_resa = 0;
    return echec("Fichier de données corrompu (%s, ligne %d)", chemin_data, no);
}