#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SALLES 20
#define MAX_RES 500
#define MAX_MOIS 120
#define MAX_ATTENTE 200
#define DEVISE "DT"

#define FICHIER_TARIFS "tarifs.conf"
#define FICHIER_RES "reservations.txt"
#define FICHIER_ATTENTE "attente.txt"

#define ANNULEE 0
#define CONFIRMEE 1

typedef struct
{
    char nom[50];
    int capacite;
    double tarif_horaire;
    char equipements[100];
} Salle;

typedef struct
{
    int id;
    char nom_client[50];
    char salle[50];
    char date[11];
    int heure_debut;
    int heure_fin;
    int nombre_personnes;
    double tarif;
    int statut;
} Reservation;

Salle salles[MAX_SALLES];
int nb_salles = 0;

Reservation reservations[MAX_RES];
int nb_res = 0;
int prochain_id = 1;

typedef struct
{
    int numero;
    char nom_client[50];
    char salle[50];
    char date[11];
    int heure_debut;
    int heure_fin;
    int nombre_personnes;
} Attente;

Attente attente[MAX_ATTENTE];
int nb_attente = 0;
int prochain_num_attente = 1;

void lire_ligne(char *dest, int taille)
{
    if (fgets(dest, taille, stdin) == NULL)
    {
        printf("\n");
        exit(0);
    }
    dest[strcspn(dest, "\r\n")] = '\0';
}

void lire_texte(const char *question, char *dest, int taille)
{
    int i;
    printf("%s", question);
    lire_ligne(dest, taille);
    for (i = 0; dest[i] != '\0'; i++)
        if (dest[i] == '|')
            dest[i] = ' ';
}

int lire_entier(const char *question)
{
    char tmp[50];
    printf("%s", question);
    lire_ligne(tmp, sizeof(tmp));
    return atoi(tmp);
}

double lire_reel(const char *question)
{
    char tmp[50];
    printf("%s", question);
    lire_ligne(tmp, sizeof(tmp));
    return atof(tmp);
}

int lire_oui_non(const char *question)
{
    char tmp[10];
    printf("%s", question);
    lire_ligne(tmp, sizeof(tmp));
    return tmp[0] == 'o' || tmp[0] == 'O';
}

int lire_heure(const char *question)
{
    char tmp[50];
    int h, m;
    while (1)
    {
        printf("%s", question);
        lire_ligne(tmp, sizeof(tmp));
        if (sscanf(tmp, "%d:%d", &h, &m) == 2 && h >= 0 && h <= 23 && m >= 0 && m <= 59)
            return h * 60 + m;
        printf("  Heure invalide. Exemple : 14:30\n");
    }
}

void heure_en_texte(int minutes, char *resultat)
{
    sprintf(resultat, "%02d:%02d", minutes / 60, minutes % 60);
}

int date_valide(const char *d)
{
    int annee, mois, jour;
    int jours_du_mois[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (strlen(d) != 10 || d[4] != '-' || d[7] != '-')
        return 0;
    if (sscanf(d, "%d-%d-%d", &annee, &mois, &jour) != 3)
        return 0;
    if (annee < 2000 || annee > 2100 || mois < 1 || mois > 12)
        return 0;

    if (mois == 2 && ((annee % 4 == 0 && annee % 100 != 0) || annee % 400 == 0))
        jours_du_mois[1] = 29;

    return jour >= 1 && jour <= jours_du_mois[mois - 1];
}

void sauver_tarifs(void)
{
    int i;
    FILE *f = fopen(FICHIER_TARIFS, "w");
    if (f == NULL)
    {
        printf("Erreur : impossible d'écrire %s\n", FICHIER_TARIFS);
        return;
    }
    for (i = 0; i < nb_salles; i++)
        fprintf(f, "%s|%d|%.2f|%s\n", salles[i].nom, salles[i].capacite,
                salles[i].tarif_horaire, salles[i].equipements);
    fclose(f);
}

void creer_salle(const char *nom, int capacite, double tarif, const char *equip)
{
    if (nb_salles >= MAX_SALLES)
        return;
    strcpy(salles[nb_salles].nom, nom);
    salles[nb_salles].capacite = capacite;
    salles[nb_salles].tarif_horaire = tarif;
    strcpy(salles[nb_salles].equipements, equip);
    nb_salles++;
}

void charger_tarifs(void)
{
    char ligne[300];
    char nom[50], equip[100];
    int capacite;
    double tarif;
    int n;
    FILE *f = fopen(FICHIER_TARIFS, "r");

    if (f == NULL)
    {

        creer_salle("Phone 1", 2, 500.0, "Prise, Wi-Fi");
        creer_salle("Salle 2", 6, 1500.0, "Ecran, Wi-Fi, Tableau blanc");
        creer_salle("Salle 3", 10, 2500.0, "Projecteur, Visioconference");
        creer_salle("Salle 4", 24, 5000.0, "Scene, Micros, Projecteur");
        sauver_tarifs();
        return;
    }
    while (fgets(ligne, sizeof(ligne), f) != NULL)
    {
        equip[0] = '\0';

        n = sscanf(ligne, "%49[^|]|%d|%lf|%99[^\n]", nom, &capacite, &tarif, equip);
        if (n >= 3)
            creer_salle(nom, capacite, tarif, equip);
    }
    fclose(f);
}

void menu_ajouter_salle(void)
{
    char nom[50], equip[100];
    int capacite, i, position = -1;
    double tarif;

    lire_texte("Nom de la salle : ", nom, sizeof(nom));
    if (nom[0] == '\0')
    {
        printf("Le nom est obligatoire.\n");
        return;
    }
    capacite = lire_entier("Capacité (nombre de personnes) : ");
    tarif = lire_reel("Tarif horaire (" DEVISE ") : ");
    lire_texte("Équipements : ", equip, sizeof(equip));

    if (capacite < 1 || tarif < 0)
    {
        printf("Capacité ou tarif invalide.\n");
        return;
    }

    for (i = 0; i < nb_salles; i++)
        if (strcmp(salles[i].nom, nom) == 0)
            position = i;

    if (position >= 0)
    {
        salles[position].capacite = capacite;
        salles[position].tarif_horaire = tarif;
        strcpy(salles[position].equipements, equip);
        printf("Salle modifiée.\n");
    }
    else
    {
        if (nb_salles >= MAX_SALLES)
        {
            printf("Nombre maximum de salles atteint.\n");
            return;
        }
        creer_salle(nom, capacite, tarif, equip);
        printf("Salle ajoutée.\n");
    }
    sauver_tarifs();
}

void afficher_salles(void)
{
    int i;
    printf("\n  N°  %-20s %-9s %-12s %s\n", "Nom", "Capacité", "Tarif/heure", "Équipements");
    printf("  --------------------------------------------------------------------\n");
    for (i = 0; i < nb_salles; i++)
        printf("  %-3d %-20s %-9d %-8.2f %-3s %s\n", i + 1, salles[i].nom,
               salles[i].capacite, salles[i].tarif_horaire, DEVISE, salles[i].equipements);
}

void sauver_reservations(void)
{
    int i;
    FILE *f = fopen(FICHIER_RES, "w");
    if (f == NULL)
    {
        printf("Erreur : impossible d'écrire %s\n", FICHIER_RES);
        return;
    }
    for (i = 0; i < nb_res; i++)
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d|%.2f|%d\n",
                reservations[i].id, reservations[i].nom_client, reservations[i].salle,
                reservations[i].date, reservations[i].heure_debut, reservations[i].heure_fin,
                reservations[i].nombre_personnes, reservations[i].tarif, reservations[i].statut);
    fclose(f);
}

void charger_reservations(void)
{
    char ligne[400];
    Reservation r;
    FILE *f = fopen(FICHIER_RES, "r");
    if (f == NULL)
        return;

    while (nb_res < MAX_RES && fgets(ligne, sizeof(ligne), f) != NULL)
    {
        if (sscanf(ligne, "%d|%49[^|]|%49[^|]|%10[^|]|%d|%d|%d|%lf|%d",
                   &r.id, r.nom_client, r.salle, r.date, &r.heure_debut,
                   &r.heure_fin, &r.nombre_personnes, &r.tarif, &r.statut) == 9)
        {
            reservations[nb_res] = r;
            nb_res++;
            if (r.id >= prochain_id)
                prochain_id = r.id + 1;
        }
    }
    fclose(f);
}

void nom_fichier_facture(int id, char *resultat)
{
    sprintf(resultat, "facture_%d.txt", id);
}

void generer_facture(Reservation r)
{
    char nom_fichier[50], hd[10], hf[10];
    int duree = r.heure_fin - r.heure_debut;
    FILE *f;

    nom_fichier_facture(r.id, nom_fichier);
    f = fopen(nom_fichier, "w");
    if (f == NULL)
    {
        printf("Erreur : impossible de créer la facture.\n");
        return;
    }
    heure_en_texte(r.heure_debut, hd);
    heure_en_texte(r.heure_fin, hf);

    fprintf(f, "========================================\n");
    fprintf(f, "          FACTURE N° %d\n", r.id);
    fprintf(f, "========================================\n");
    fprintf(f, "Client   : %s\n", r.nom_client);
    fprintf(f, "Salle    : %s\n", r.salle);
    fprintf(f, "Date     : %s\n", r.date);
    fprintf(f, "Horaire  : %s - %s\n", hd, hf);
    fprintf(f, "Durée    : %dh%02d\n", duree / 60, duree % 60);
    fprintf(f, "----------------------------------------\n");
    fprintf(f, "MONTANT  : %.2f %s\n", r.tarif, DEVISE);
    fprintf(f, "========================================\n");
    fprintf(f, "Merci de votre confiance - MeetSpace\n");
    fclose(f);
}

void menu_afficher_facture(void)
{
    char nom_fichier[50], ligne[200];
    int id = lire_entier("Numéro de la réservation : ");
    FILE *f;

    nom_fichier_facture(id, nom_fichier);
    f = fopen(nom_fichier, "r");
    if (f == NULL)
    {
        printf("Aucune facture pour la réservation %d.\n", id);
        return;
    }
    printf("\n");
    while (fgets(ligne, sizeof(ligne), f) != NULL)
        printf("%s", ligne);
    fclose(f);
}

double calculer_tarif(Salle s, int debut, int fin)
{
    return s.tarif_horaire * (fin - debut) / 60.0;
}

int chercher_conflit(const char *salle, const char *date, int debut, int fin)
{
    int i;
    for (i = 0; i < nb_res; i++)
    {
        if (reservations[i].statut != CONFIRMEE)
            continue;
        if (strcmp(reservations[i].salle, salle) != 0)
            continue;
        if (strcmp(reservations[i].date, date) != 0)
            continue;
        if (debut < reservations[i].heure_fin && fin > reservations[i].heure_debut)
            return i;
    }
    return -1;
}

int chercher_salle(const char *nom)
{
    int i;
    for (i = 0; i < nb_salles; i++)
        if (strcmp(salles[i].nom, nom) == 0)
            return i;
    return -1;
}

Reservation enregistrer_reservation(Reservation r, Salle s)
{
    r.id = prochain_id;
    prochain_id++;
    strcpy(r.salle, s.nom);
    r.tarif = calculer_tarif(s, r.heure_debut, r.heure_fin);
    r.statut = CONFIRMEE;

    reservations[nb_res] = r;
    nb_res++;

    sauver_reservations();
    generer_facture(r);
    return r;
}

void sauver_attente(void)
{
    int i;
    FILE *f = fopen(FICHIER_ATTENTE, "w");
    if (f == NULL)
    {
        printf("Erreur : impossible d'écrire %s\n", FICHIER_ATTENTE);
        return;
    }
    for (i = 0; i < nb_attente; i++)
        fprintf(f, "%d|%s|%s|%s|%d|%d|%d\n",
                attente[i].numero, attente[i].nom_client, attente[i].salle,
                attente[i].date, attente[i].heure_debut, attente[i].heure_fin,
                attente[i].nombre_personnes);
    fclose(f);
}

void charger_attente(void)
{
    char ligne[300];
    Attente a;
    FILE *f = fopen(FICHIER_ATTENTE, "r");
    if (f == NULL)
        return;

    while (nb_attente < MAX_ATTENTE && fgets(ligne, sizeof(ligne), f) != NULL)
    {
        if (sscanf(ligne, "%d|%49[^|]|%49[^|]|%10[^|]|%d|%d|%d",
                   &a.numero, a.nom_client, a.salle, a.date,
                   &a.heure_debut, &a.heure_fin, &a.nombre_personnes) == 7)
        {
            attente[nb_attente] = a;
            nb_attente++;
            if (a.numero >= prochain_num_attente)
                prochain_num_attente = a.numero + 1;
        }
    }
    fclose(f);
}

int ajouter_en_attente(Reservation r)
{
    Attente *a;
    if (nb_attente >= MAX_ATTENTE)
        return 0;

    a = &attente[nb_attente];
    a->numero = prochain_num_attente;
    prochain_num_attente++;
    strcpy(a->nom_client, r.nom_client);
    strcpy(a->salle, r.salle);
    strcpy(a->date, r.date);
    a->heure_debut = r.heure_debut;
    a->heure_fin = r.heure_fin;
    a->nombre_personnes = r.nombre_personnes;
    nb_attente++;

    sauver_attente();
    return a->numero;
}

void retirer_attente(int position)
{
    int i;
    for (i = position; i < nb_attente - 1; i++)
        attente[i] = attente[i + 1];
    nb_attente--;
}

void traiter_salle_attente(const char *salle, const char *date)
{
    int i = 0, s, promus = 0;
    char hd[10], hf[10];
    Reservation r;

    while (i < nb_attente)
    {
        if (strcmp(attente[i].salle, salle) == 0 &&
            strcmp(attente[i].date, date) == 0 &&
            nb_res < MAX_RES &&
            chercher_conflit(salle, date, attente[i].heure_debut, attente[i].heure_fin) < 0)
        {
            s = chercher_salle(salle);
            if (s >= 0 && attente[i].nombre_personnes <= salles[s].capacite)
            {
                strcpy(r.nom_client, attente[i].nom_client);
                strcpy(r.date, attente[i].date);
                r.heure_debut = attente[i].heure_debut;
                r.heure_fin = attente[i].heure_fin;
                r.nombre_personnes = attente[i].nombre_personnes;

                r = enregistrer_reservation(r, salles[s]);

                heure_en_texte(r.heure_debut, hd);
                heure_en_texte(r.heure_fin, hf);
                printf("[SALLE D'ATTENTE] %s obtient %s le %s de %s à %s "
                       "(réservation n°%d, %.2f %s).\n",
                       r.nom_client, r.salle, r.date, hd, hf, r.id, r.tarif, DEVISE);

                retirer_attente(i);
                promus++;
                continue;
            }
        }
        i++;
    }
    if (promus > 0)
        sauver_attente();
}

void menu_salle_attente(void)
{
    int i, num;
    char hd[10], hf[10];

    if (nb_attente == 0)
    {
        printf("La salle d'attente est vide.\n");
        return;
    }
    printf("\n  N°  %-14s %-16s %-11s %-12s %s\n",
           "Client", "Salle", "Date", "Horaire", "Pers");
    printf("  ----------------------------------------------------------------\n");
    for (i = 0; i < nb_attente; i++)
    {
        heure_en_texte(attente[i].heure_debut, hd);
        heure_en_texte(attente[i].heure_fin, hf);
        printf("  %-3d %-14s %-16s %-11s %s-%s  %d\n",
               attente[i].numero, attente[i].nom_client, attente[i].salle,
               attente[i].date, hd, hf, attente[i].nombre_personnes);
    }

    num = lire_entier("\nNuméro à retirer de la salle d'attente (0 = retour) : ");
    if (num == 0)
        return;
    for (i = 0; i < nb_attente; i++)
    {
        if (attente[i].numero == num)
        {
            retirer_attente(i);
            sauver_attente();
            printf("Demande n°%d retirée de la salle d'attente.\n", num);
            return;
        }
    }
    printf("Numéro introuvable.\n");
}

void menu_nouvelle_reservation(void)
{
    Reservation r;
    char date_saisie[40], hd[10], hf[10];
    int choix, conflit, num, i, position;

    if (nb_salles == 0)
    {
        printf("Aucune salle : ajoutez d'abord une salle.\n");
        return;
    }
    if (nb_res >= MAX_RES)
    {
        printf("Nombre maximum de réservations atteint.\n");
        return;
    }

    afficher_salles();
    choix = lire_entier("\nNuméro de la salle : ");
    if (choix < 1 || choix > nb_salles)
    {
        printf("Salle invalide.\n");
        return;
    }
    Salle s = salles[choix - 1];

    lire_texte("Nom du client : ", r.nom_client, sizeof(r.nom_client));
    if (r.nom_client[0] == '\0')
    {
        printf("Le nom du client est obligatoire.\n");
        return;
    }
    do
    {
        lire_texte("Date (AAAA-MM-JJ) : ", date_saisie, sizeof(date_saisie));
        if (!date_valide(date_saisie))
            printf("  Date invalide. Exemple : 2026-12-24\n");
    } while (!date_valide(date_saisie));
    strcpy(r.date, date_saisie);

    do
    {
        r.heure_debut = lire_heure("Heure de début (HH:MM) : ");
        r.heure_fin = lire_heure("Heure de fin   (HH:MM) : ");
        if (r.heure_fin <= r.heure_debut)
            printf("  L'heure de fin doit être après l'heure de début.\n");
    } while (r.heure_fin <= r.heure_debut);

    r.nombre_personnes = lire_entier("Nombre de personnes : ");
    if (r.nombre_personnes < 1)
    {
        printf("Le nombre de personnes doit être au moins 1.\n");
        return;
    }

    if (r.nombre_personnes > s.capacite)
    {
        printf("\n[REFUSÉ] Capacité insuffisante : %s accueille %d personnes maximum.\n",
               s.nom, s.capacite);
        return;
    }

    conflit = chercher_conflit(s.nom, r.date, r.heure_debut, r.heure_fin);
    if (conflit >= 0)
    {
        heure_en_texte(reservations[conflit].heure_debut, hd);
        heure_en_texte(reservations[conflit].heure_fin, hf);
        printf("\n[REFUSÉ] %s est déjà réservée le %s de %s à %s (client : %s).\n",
               s.nom, r.date, hd, hf, reservations[conflit].nom_client);

        if (lire_oui_non("Placer le client en salle d'attente pour ce créneau ? (o/n) : "))
        {
            strcpy(r.salle, s.nom);
            num = ajouter_en_attente(r);
            if (num == 0)
            {
                printf("La salle d'attente est pleine.\n");
                return;
            }

            position = 0;
            for (i = 0; i < nb_attente; i++)
                if (strcmp(attente[i].salle, s.nom) == 0 && strcmp(attente[i].date, r.date) == 0)
                    position++;
            printf("[ATTENTE] %s est en salle d'attente (n°%d, position %d pour %s le %s).\n",
                   r.nom_client, num, position, s.nom, r.date);
            printf("          La réservation sera faite automatiquement si le créneau se libère.\n");
        }
        return;
    }

    r = enregistrer_reservation(r, s);

    printf("\n[OK] Réservation n°%d confirmée. Montant : %.2f %s\n", r.id, r.tarif, DEVISE);
    printf("     La facture a été enregistrée dans facture_%d.txt\n", r.id);
}

void menu_afficher_reservations(void)
{
    int i;
    char hd[10], hf[10];

    if (nb_res == 0)
    {
        printf("Aucune réservation.\n");
        return;
    }
    printf("\n  ID  %-14s %-16s %-11s %-12s %-4s %-10s %s\n",
           "Client", "Salle", "Date", "Horaire", "Pers", "Montant", "Statut");
    printf("  ------------------------------------------------------------------------------------\n");
    for (i = 0; i < nb_res; i++)
    {
        heure_en_texte(reservations[i].heure_debut, hd);
        heure_en_texte(reservations[i].heure_fin, hf);
        printf("  %-3d %-14s %-16s %-11s %s-%s %-4d %-10.2f %s\n",
               reservations[i].id, reservations[i].nom_client, reservations[i].salle,
               reservations[i].date, hd, hf, reservations[i].nombre_personnes,
               reservations[i].tarif,
               reservations[i].statut == CONFIRMEE ? "confirmée" : "annulée");
    }
}

void menu_annuler_reservation(void)
{
    int i, id;
    char nom_fichier[50];

    id = lire_entier("Numéro de la réservation à annuler : ");
    for (i = 0; i < nb_res; i++)
    {
        if (reservations[i].id == id)
        {
            if (reservations[i].statut == ANNULEE)
            {
                printf("Cette réservation est déjà annulée.\n");
                return;
            }
            reservations[i].statut = ANNULEE;
            nom_fichier_facture(id, nom_fichier);
            remove(nom_fichier);
            sauver_reservations();
            printf("Réservation %d annulée.\n", id);
            traiter_salle_attente(reservations[i].salle, reservations[i].date);
            return;
        }
    }
    printf("Réservation introuvable.\n");
}

typedef struct
{
    char mois[8];
    int nombre;
} StatMois;

void menu_statistiques(void)
{
    int i, j, k;
    int nb_par_salle[MAX_SALLES];
    double ca_par_salle[MAX_SALLES];
    int ordre[MAX_SALLES];
    double ca_total = 0;
    int nb_confirmees = 0;
    StatMois stats[MAX_MOIS];
    int nb_mois = 0;
    char mois[8];

    for (i = 0; i < nb_salles; i++)
    {
        nb_par_salle[i] = 0;
        ca_par_salle[i] = 0;
        ordre[i] = i;
        for (j = 0; j < nb_res; j++)
            if (reservations[j].statut == CONFIRMEE &&
                strcmp(reservations[j].salle, salles[i].nom) == 0)
            {
                nb_par_salle[i]++;
                ca_par_salle[i] += reservations[j].tarif;
            }
        ca_total += ca_par_salle[i];
    }

    printf("\n CHIFFRE D'AFFAIRES PAR SALLE :\n");
    for (i = 0; i < nb_salles; i++)
        printf("  %-20s %10.2f %s  (%d réservation(s))\n",
               salles[i].nom, ca_par_salle[i], DEVISE, nb_par_salle[i]);
    printf("  %-20s %10.2f %s\n", "TOTAL", ca_total, DEVISE);

    for (j = 0; j < nb_res; j++)
    {
        if (reservations[j].statut != CONFIRMEE)
            continue;
        nb_confirmees++;
        strncpy(mois, reservations[j].date, 7);
        mois[7] = '\0';

        k = -1;
        for (i = 0; i < nb_mois; i++)
            if (strcmp(stats[i].mois, mois) == 0)
                k = i;
        if (k == -1 && nb_mois < MAX_MOIS)
        {
            strcpy(stats[nb_mois].mois, mois);
            stats[nb_mois].nombre = 0;
            k = nb_mois;
            nb_mois++;
        }
        if (k >= 0)
            stats[k].nombre++;
    }

    for (i = 0; i < nb_mois - 1; i++)
        for (j = 0; j < nb_mois - 1 - i; j++)
            if (strcmp(stats[j].mois, stats[j + 1].mois) > 0)
            {
                StatMois temp = stats[j];
                stats[j] = stats[j + 1];
                stats[j + 1] = temp;
            }

    printf("\n===== RÉSERVATIONS PAR MOIS =====\n");
    if (nb_mois == 0)
        printf("  (aucune)\n");
    for (i = 0; i < nb_mois; i++)
        printf("  %s : %d réservation(s)\n", stats[i].mois, stats[i].nombre);

    for (i = 0; i < nb_salles - 1; i++)
        for (j = 0; j < nb_salles - 1 - i; j++)
            if (nb_par_salle[ordre[j]] < nb_par_salle[ordre[j + 1]])
            {
                int temp = ordre[j];
                ordre[j] = ordre[j + 1];
                ordre[j + 1] = temp;
            }

    printf("\n===== SALLES LES PLUS POPULAIRES =====\n");
    for (i = 0; i < nb_salles; i++)
        printf("  %d. %-20s %d réservation(s)\n", i + 1,
               salles[ordre[i]].nom, nb_par_salle[ordre[i]]);

    printf("\nRéservations confirmées au total : %d\n", nb_confirmees);
    printf("Clients en salle d'attente       : %d\n", nb_attente);
}

void afficher_menu(void)
{
    printf("\n MEETSPACE : \n");
    printf(" 1. Nouvelle réservation\n");
    printf(" 2. Liste des réservations\n");
    printf(" 3. Annuler une réservation\n");
    printf(" 4. Afficher une facture\n");
    printf(" 5. Liste des salles et tarifs\n");
    printf(" 6. Ajouter / modifier une salle\n");
    printf(" 7. Statistiques\n");
    printf(" 8. Salle d'attente\n");
    printf(" 0. Quitter\n");
    printf("\n");
}

int main(void)
{
    int choix;

    charger_tarifs();
    charger_reservations();
    charger_attente();
    printf("%d salle(s), %d réservation(s) et %d client(s) en attente chargé(s).\n",
           nb_salles, nb_res, nb_attente);

    do
    {
        afficher_menu();
        choix = lire_entier("Votre choix : ");
        switch (choix)
        {
        case 1:
            menu_nouvelle_reservation();
            break;
        case 2:
            menu_afficher_reservations();
            break;
        case 3:
            menu_annuler_reservation();
            break;
        case 4:
            menu_afficher_facture();
            break;
        case 5:
            afficher_salles();
            break;
        case 6:
            menu_ajouter_salle();
            break;
        case 7:
            menu_statistiques();
            break;
        case 8:
            menu_salle_attente();
            break;
        case 0:
            printf("Au revoir !\n");
            break;
        default:
            printf("Choix invalide.\n");
        }
    } while (choix != 0);

    return 0;
}