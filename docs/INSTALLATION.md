# Installer AUREA sur plusieurs PC

Un PC garde la base Oracle et le **serveur AUREA**. Tous les autres PC n'ont que l'application. Rien n'est partagé
sans passer par le serveur, qui vérifie chaque demande.

## 1. Le PC serveur (une seule fois)

Il faut Oracle Database XE et Qt 6.7.3 (MinGW 64 bits).

1. Double-cliquez sur `Server.bat`.
2. Tapez le mot de passe Oracle de **SYSTEM**. La base `INTEGRATION` est créée ; si elle existe déjà, ses données sont
   gardées et son mot de passe vous est demandé.
3. Choisissez l'identifiant et le mot de passe du premier administrateur (10 caractères au moins).
4. Répondez **O** pour autoriser les autres PC à travers le pare-feu (réseaux privés seulement).
5. Réglez Windows pour que ce PC ne se mette pas en veille : sans lui, aucun poste ne fonctionne.
6. Gardez la fenêtre ouverte : c'est le serveur. `Ctrl+C` l'arrête, `Server.bat` le relance.
   Après un redémarrage du PC, il faut le relancer.

Le réseau doit être déclaré **privé** dans Windows (Paramètres › Réseau et Internet › Propriétés).

## 2. Les autres PC

1. Sur le PC serveur, double-cliquez sur `Package.bat`.
2. Copiez le dossier `dist\AUREA-Client` sur chaque PC (clé USB ou dossier partagé).
3. Ouvrez `AUREA.exe`. Ni Qt ni Oracle ne sont nécessaires.

Si l'adresse du PC serveur change, relancez `Server.bat` et recopiez seulement `aurea.client.ini` à côté de chaque
`AUREA.exe`. Le mieux est de réserver une adresse fixe au PC serveur dans la box.

## 3. Les comptes

- L'administrateur ouvre **Employés**, choisit une fiche, **Modifier**, puis **Compte d'accès**.
- Le mot de passe temporaire s'affiche une seule fois ; l'employé le remplace à sa première connexion.
- **Nouveau mot de passe** et **Désactiver** déconnectent aussitôt la personne.
- Cinq mots de passe faux bloquent l'identifiant cinq minutes.

- **Administrateurs** (menu de gauche) : ajouter un administrateur, lui donner un nouveau mot de passe, le désactiver.
- **Mot de passe** (bureau de l'employé) : chacun peut changer le sien.

Mot de passe du seul administrateur oublié : sur le PC serveur, ouvrez une fenêtre dans le dossier du projet et tapez
`Server.bat -MotDePasse identifiant`. Le nouveau mot de passe est demandé.

Connexion par badge : sur le PC du lecteur, l'administrateur se connecte puis ouvre **Badges** ›
**Autoriser ce poste**. Il peut retirer cette autorisation depuis n'importe quel PC.

## 4. Fichiers à ne pas donner

| Fichier | Contenu |
|---|---|
| `serveur.local.ini` | mot de passe de la base : reste sur le PC serveur |
| `aurea.pfx` | identité du serveur : reste sur le PC serveur |
| `aurea.client.ini` | adresse et empreinte du serveur : aucun secret, à copier sur chaque PC |

Le journal du serveur est dans `build\serveur\journaux`. Il ne contient ni mot de passe ni contenu de formulaire.

Sauvegarde : la base Oracle contient tout. Sauvegardez-la avec `expdp integration` et gardez une copie de
`serveur.local.ini` et `aurea.pfx`.

Ancienne version : ses séances de travail, tâches et journal étaient dans un fichier propre à chaque PC
(`activity.sqlite`). Ils ne sont **pas repris**. Les employés, clients, commandes, matières et production, qui étaient
dans Oracle, sont gardés.

Si la base existait déjà, son mot de passe peut expirer (réglage d'Oracle, 180 jours en général) et le serveur ne
pourrait plus s'y connecter. Changez-le dans Oracle, puis dans `serveur.local.ini`.

## 5. En cas de problème

| Message | Que faire |
|---|---|
| Serveur injoignable | Le serveur est-il lancé ? Même réseau ? Réseau privé ? Pare-feu autorisé ? |
| Le certificat du serveur ne correspond pas | Recopiez `aurea.client.ini` depuis le PC serveur. |
| Connexion au serveur perdue, reconnexion en cours… | Rien : AUREA se reconnecte seul et recharge les listes. |
| Fin de journée pendant une coupure | Les heures restent sur ce PC. L'employé se reconnecte sur ce même PC pour les envoyer. |
| Badge non autorisé sur ce poste | Voir la partie 3. |

## 6. Essais

- `Tests\run.ps1` : le serveur et la base, sur la base séparée `integration_test`.
- `Tests\scenario.ps1` : les classes de l'application contre le vrai serveur, dont six postes en même temps.

### Scénario demandé, joué le 29/12/2026

Sur **un seul PC**, avec plusieurs copies de l'application, chacune connectée par le réseau chiffré.
**Pas encore essayé sur des PC séparés.**

| Étape | Résultat |
|---|---|
| 1. Lancer le serveur | Réussi |
| 2 et 3. Ouvrir AUREA, se connecter en administrateur | Réussi |
| 4 et 5. Ouvrir AUREA une deuxième fois, se connecter en employé | Réussi, mot de passe temporaire remplacé |
| 6 et 7. Demande de congé de l'employé, reçue par l'administrateur sans actualiser | Réussi, réponse reçue de même |
| 8. Un autre employé en plus | Réussi, les deux apparaissent actifs |
| 9. Opérations simultanées | Six postes, 1 200 opérations et 500 réponses : aucune perdue ni répétée |
| 10. Redémarrer serveur et postes | Listes identiques, temps de travail conservé |
