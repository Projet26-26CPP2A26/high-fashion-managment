# AUREA - Atelier haute couture

Application Qt / C++ qui réunit les cinq modules de l'équipe dans une seule fenêtre, avec une seule base Oracle.

**Intégration réalisée par Mohamed Hsan Alimi (HsanAlimi).**

## Modules

| Module | Auteur | Arduino |
|---|---|---|
| Employés | Mohamed Hsan Alimi | Pointage par badge |
| Clients | menyarax | Alerte de retouche |
| Commandes | Yasmine-02345 | Alerte de retard |
| Matières | yazouzi909-arch | Borne de stock |
| Production | rayenghouili | - |

## Travail d'intégration

- Fenêtre principale commune, avec une barre de modules et des onglets
- Même style graphique pour tous les modules
- Une base Oracle partagée, avec ses scripts de création et ses données de démonstration
- Une seule connexion Arduino partagée entre les modules
- Liens entre les modules : une commande utilise les matières du stock et met à jour le score du client

## Dossiers

| Dossier | Contenu |
|---|---|
| `Integration` | Fenêtre principale et éléments partagés |
| `Database` | Scripts Oracle |
| `Employes`, `Clients`, `Commandes`, `Matieres`, `Production` | Un dossier par module |
| `Resources` | Images, polices et styles |

## Lancer le projet

1. Installer Qt 6.7.3 (MinGW 64 bits), Oracle et la source ODBC `Source_Projet2A`
2. Lancer `CreateDatabase.bat` une seule fois
3. Lancer `Run.bat`
