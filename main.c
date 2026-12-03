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