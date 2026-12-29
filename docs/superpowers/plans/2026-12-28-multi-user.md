# AUREA Multi-User Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn AUREA into a client/server application where the administrator and employees work from different PCs on the same live Oracle data.

**Architecture:** A new console program, `AUREA_Server`, compiles the existing business classes with their SQL and offers them as named, permission-checked operations over HTTPS, plus one WebSocket per client for live changes. The existing app keeps the same class headers but links versions that call the server, so the screens change very little.

**Tech Stack:** C++17, Qt 6.7.3 MinGW 64-bit (Widgets, Network, HttpServer, WebSockets, Sql/QODBC, Concurrent, Test), qmake, Oracle.

**Spec:** `docs/superpowers/specs/2026-12-28-multi-user-design.md`

## Global Constraints

- Qt 6.7.3 only. The 6.11.2 kit on this PC has no WebSockets, HttpServer or SerialPort module.
- No new third-party library. Encryption must work with Qt's `schannel` backend, because client PCs have no OpenSSL.
- Do not edit `Clients/Crud/clientspage.ui`, `Employes/Crud/employees.ui`, `Matieres/Crud/materialspage.ui` or `Resources/Assets/theme.qss`. New widgets are built in code with the existing theme properties.
- All text shown to users is in French, in the tone of the existing screens.
- The client never contains SQL, a database password, an account password or an API secret. It never links `Database/oracleconnection.cpp`.
- The server never accepts SQL or a table name from a client.
- Existing Oracle data is kept. Schema changes only add tables and columns.
- Oracle stores an empty string as NULL: test emptiness with `IS NULL`, and convert NULL to `""` in JSON.
- Dates and times recorded for shared data come from the server clock.
- File suffixes: `*_sql.cpp` is server only, `*_distant.cpp` is client only, every other `.cpp` is shared.

## Decisions

| Subject | Value |
|---|---|
| Ports | HTTPS 8443, WebSocket (TLS) 8444, both configurable |
| Password hash | PBKDF2-SHA256, 600,000 iterations, 16-byte random salt, 32-byte result, computed off the main thread (0.8 s measured) |
| Password rule | At least 10 characters; temporary passwords must be changed at first login |
| Session | 32 random bytes; only its SHA-256 is stored; expires after 12 h, or 30 min without a request or an open WebSocket |
| Lockout | 5 failures lock the login for 5 minutes |
| Request | `POST /api/<operation>`, JSON body, headers `Authorization: Bearer`, `X-Requete` (UUID, writes only) |
| Reply | `{"ok":true,"donnees":…}` or `{"ok":false,"erreur":"<code>","message":"<French text>"}` |
| Error codes | `invalide` 400, `non_connecte` 401, `interdit` 403, `introuvable` 404, `conflit` 409, `verrouille` 429, `base` 503 |
| Event | `{"n":<per-connection counter>,"sujets":["…"]}` or `{"n":…,"notification":{…}}` |
| Subjects | `employes pointages taches seances journal badges clients commandes matieres production environnement demandes notifications comptes postes parametres` |
| Client timeout | 8 s; a write is retried once with the same `X-Requete` |
| WebSocket | Ping every 10 s, dead after 25 s; client reconnects after 1, 2, 4, 8, then 15 s |
| Attachments | png jpg jpeg pdf docx xlsx txt, 10 MB, stored as BLOB |

## Review Focus

1. An employee's PC loses the network for ten minutes, then returns: worked time is neither lost nor counted twice (Task 6).
2. An employee is deleted while logged in: their session closes with a clear message (Task 5).
3. Names with accents or apostrophes, and fields left empty, come back exactly as typed (Task 5).
4. The client PC's clock is wrong by an hour: online status and today's lists are still right (Task 6).
5. The server PC restarts and Oracle is not ready yet: the server waits and clients recover without being restarted (Task 4).

## File Structure

```
Reseau/Commun/    protocole.{h,cpp}  conversions.{h,cpp}          shared
Reseau/Client/    api.{h,cpp}  clientconfig.{h,cpp}  bandeau.{h,cpp}   app only
Serveur/          Serveur.pro  main.cpp  serveur.{h,cpp}  operations.{h,cpp}
                  motdepasse.{h,cpp}  comptes.{h,cpp}  presence.{h,cpp}  registre_*.cpp
Database/         oracleconnection.* (server only)  04_multi_utilisateur.sql  create.ps1  update.ps1
Employes/Comptes/ comptedialog.{h,cpp}  motdepassedialog.{h,cpp}
Employes/Demandes/ demandes.{h}  demandes_sql.cpp  demandes_distant.cpp  demandedialog.*  demandesboard.*
Employes/Notifications/ notifications.{h}  notifications_sql.cpp  notifications_distant.cpp  cloche.*
Tests/            Tests.pro  main.cpp  tst_*.cpp
Server.bat  server.ps1  Package.bat  package.ps1  docs/INSTALLATION.md
```

Each business class with SQL is split in place: rules stay in the current file, SQL moves to `<name>_sql.cpp`, and `<name>_distant.cpp` implements the same functions through `Api`. This covers `client`, `retouches`, `order`, `releveenv`, `stockmessage`, `materialrepository`, `productionstore`, `employeerepository`, `pointage`, `affectation`, `badgeservice`, `activitystore`, and the query in `assistantdata`.

## Operations and permissions

| Access | Operations |
|---|---|
| Public | `connexion.motdepasse`, `connexion.badge` (approved PC only), `serveur.etat` |
| Any session | `connexion.fin`, `connexion.changer`, `notifications.liste`, `notifications.lues`, `profil.lire` |
| Employee, own records only | `seances.ouvrir/enregistrer/fermer`, `taches.miennes/demarrer/temps/etapes/deposer`, `fichiers.envoyer`, `journal.noter`, `demandes.creer`, `demandes.miennes` |
| Administrator | `employes.*`, `comptes.*`, `postes.*`, `pointages.*`, `affectations.*`, `seances.liste`, `taches.liste/ouvertes/aRevoir/revoir`, `badges.*`, `journal.*`, `parametres.*`, `demandes.liste/decider`, `clients.*`, `mesures.*`, `commandes.*`, `matieres.*`, `production.*`, `environnement.*` |
| Owner or administrator | `fichiers.lire` |

The employee id always comes from the session, never from the request.

---

### Task 1: Safety copy, build setup and test program

**Files:**
- Create: `Tests/Tests.pro`, `Tests/main.cpp`, `Tests/tst_outils.cpp`
- Modify: `run.ps1` (lines 11-12), `.gitignore`

**Interfaces:**
- Produces: `Find-Qt` in `run.ps1`, returning the first existing root among `C:\Qt`, `D:\QT`. `Tests.exe` runs every `tst_*` class and returns the number of failures.

- [ ] **Step 1:** Copy the project to `D:\AUREA_sauvegarde_2026-12-28`, then `git init` in the project and commit the untouched files as `original project`. The `.gitignore` must exclude `serveur.local.ini`, `aurea.client.ini`, `*.pfx`, `build/` and `dist/` before the first commit.
- [ ] **Step 2:** Write `tst_outils.cpp` with `QCOMPARE(clockText(3661), QString("01:01:01"))`.
- [ ] **Step 3:** Build and run `Tests.exe`. Expected: `Totals: … 0 failed`.
- [ ] **Step 4:** Make `run.ps1` use `Find-Qt`; run `.\run.ps1 -Verifier`. Expected: compilation finishes with the kit on `D:\QT`.
- [ ] **Step 5:** Commit.

### Task 2: Protocol, operations and permission checks

**Files:**
- Create: `Reseau/Commun/protocole.{h,cpp}`, `Serveur/operations.{h,cpp}`
- Test: `Tests/tst_operations.cpp`

**Interfaces:**
- Produces:
  - `enum class Erreur { Aucune, Invalide, NonConnecte, Interdit, Introuvable, Conflit, Verrouille, Base, HorsLigne }`, `QString Protocole::code(Erreur)`, `int Protocole::http(Erreur)`
  - `enum class Acces { Public, Connecte, Employe, Admin }`
  - `class Appelant { int compte, employe; bool admin; QString poste; }`
  - `class Resultat { QJsonValue donnees; Erreur erreur; QString message; QSet<QString> sujets; QSet<int> employes; }`
  - `void Operations::ajouter(const QString &nom, Acces, bool ecriture, std::function<Resultat(const Appelant &, const QJsonObject &)>)`
  - `Resultat Operations::executer(const QString &nom, const Appelant &, const QJsonObject &args, const QString &requete)`
  - Hooks `std::function<bool()> debut, valider; std::function<void()> annuler; std::function<bool(const QString &requete, Resultat *)> dejaFaite`

- [ ] **Step 1:** Write failing tests:
  - `employeRefuseSurOperationAdmin`: an employee calling an `Admin` operation gets `Interdit` and the handler is not called.
  - `anonymeRefuse`: `compte == 0` on a `Connecte` operation gets `NonConnecte`.
  - `adminSansFicheRefuseSurOperationEmploye`: an administrator without an employee record gets `Interdit` on an `Employe` operation.
  - `operationInconnue`: gets `Introuvable`.
  - `echecAnnule`: a handler returning `Invalide` calls `annuler` once and `valider` never.
  - `ecritureSansRequeteRefusee`: a write without a request id gets `Invalide`.
  - `memeRequeteUneFois`: the same id twice runs the handler once and returns the same data.
- [ ] **Step 2:** Run, see them fail to compile; implement; run. Expected: all pass.
- [ ] **Step 3:** Commit.

### Task 3: Encrypted server and client connection

**Files:**
- Create: `Serveur/Serveur.pro`, `Serveur/main.cpp`, `Serveur/serveur.{h,cpp}`, `Serveur/presence.{h,cpp}`, `Reseau/Client/api.{h,cpp}`, `Reseau/Client/clientconfig.{h,cpp}`
- Test: `Tests/tst_reseau.cpp`

**Interfaces:**
- Consumes: `Operations` from Task 2.
- Produces:
  - `bool Serveur::demarrer(const QSslCertificate &, const QSslKey &, quint16 https, quint16 wss)`; `std::function<Appelant(const QByteArray &jeton)> Serveur::identifier`; `void Serveur::diffuser(const Resultat &)`; `void Serveur::notifier(int compte, const QJsonObject &)`; `void Serveur::couper(int compte, const QString &raison)`
  - `QSet<int> Presence::employes()`; signal `Presence::change(int employe, bool enLigne)`
  - `class Reponse { bool ok; Erreur erreur; QString message; QJsonValue donnees; }`
  - `static Api &Api::instance()`, `Reponse Api::appeler(const QString &op, const QJsonObject &args = {})`, `Reponse Api::lire(const QString &op, const QJsonObject &args, const QStringList &sujets)`, `void Api::appelerAsync(const QString &op, const QJsonObject &args, QObject *contexte, std::function<void(const Reponse &)>)`, `bool Api::enLigne() const`
  - Signals `change(QSet<QString> sujets)`, `lien(bool enLigne)`, `sessionFinie(QString raison)`, `notification(QJsonObject)`
  - `aurea.client.ini`: `serveur`, `https`, `wss`, `empreinte` (SHA-256 of the certificate)

Network traffic runs in its own thread; `appeler` blocks the caller on a condition, so no screen code runs in the middle of a call. When the link is known to be down it returns `HorsLigne` immediately. `lire` answers from memory until an event names one of its subjects.

- [ ] **Step 1:** Write failing tests with an in-process server, a certificate from `Tests/certificat_test.ps1`, and both the `schannel` and `openssl` backends when present:
  - `appelSimple`: an operation returning `{"a":"é"}` comes back identical.
  - `mauvaiseEmpreinteRefusee`: a client configured with another fingerprint never sends its request.
  - `lectureEnMemoire`: two `lire` calls reach the server once; after `diffuser` with that subject, a third call reaches it again.
  - `evenementFiltre`: an event for employee 3 is not received by employee 4, and is received by an administrator.
  - `coupureEtRetour`: stop the server, `lien(false)` within 25 s and `appeler` returns `HorsLigne` in under 100 ms; restart it, `lien(true)` and `change` naming every subject.
  - `reponsePerdue`: the server drops the first reply to a write; the client retries and the handler has run once.
  - `presenceReelle`: `Presence::employes()` contains the id only while the WebSocket is open.
- [ ] **Step 2:** Implement until all pass.
- [ ] **Step 3:** Commit.

### Task 4: Database, accounts and login on the server

**Needs Oracle.** From here on, tests use a separate Oracle user, `integration_test`, and never the real data. Without it the tests report `SKIP`, and nothing may be reported as verified.

**Files:**
- Create: `Database/04_multi_utilisateur.sql`, `Database/update.ps1`, `Serveur/motdepasse.{h,cpp}`, `Serveur/comptes.{h,cpp}`, `Serveur/registre_comptes.cpp`
- Modify: `Database/create.ps1` (service `XE` or `XEPDB1`, `-Test` switch, runs `04`), `Database/oracleconnection.{h,cpp}` (settings from `serveur.local.ini`, connection without a DSN, reopen after a lost connection)
- Test: `Tests/tst_comptes.cpp`

**Interfaces:**
- Produces:
  - Tables `comptes`, `connexions`, `postes`, `seances_travail`, `taches_employe`, `pointages`, `journal`, `passages`, `parametres`, `depots`, `demandes`, `notifications`, `requetes_traitees`, with foreign keys to `employees`; column `version NUMBER(10) DEFAULT 1 NOT NULL` on `employees`, `clients`, `commandes`, `materials`, `tache`
  - `MotDePasse::Empreinte MotDePasse::creer(const QString &)`, `bool MotDePasse::verifier(const QString &, const Empreinte &)`
  - `Comptes::connecter(identifiant, motDePasse, poste)`, `connecterBadge(uid, cleDePoste)`, `identifier(jeton)`, `fermer(jeton)`, `changer(...)`, `creer(employe, identifiant, role)`, `reinitialiser(compte)`, `activer(compte, bool)`
  - Command line: `AUREA_Server --creer-admin <identifiant>` asks for the password twice without showing it; `AUREA_Server --verifier` replaces the app's `--oracle-test`

- [ ] **Step 1:** Write failing tests:
  - `empreinteUnique`: hashing the same text twice gives different salts and both verify; a different text does not.
  - `cinqEchecsVerrouillent`: the sixth attempt, even with the right password, gets `Verrouille`.
  - `memeMessage`: an unknown login and a wrong password return the same code and text.
  - `jetonJamaisStocke`: the token does not appear in `connexions`.
  - `sessionExpiree`: past 12 h, or 30 min idle, `identifier` returns an empty caller.
  - `motDePasseTemporaire`: before the change, only `connexion.changer` and `connexion.fin` are allowed.
  - `compteDesactive`: disabling an account ends its open sessions.
  - `badgePosteInconnu`: `connecterBadge` with an unknown station key gets `Interdit`.
  - `oracleAbsentPuisPresent`: with the database unreachable the server stays up and answers `Base`; once reachable, the next call succeeds.
- [ ] **Step 2:** Implement; run on `integration_test`. Expected: all pass, 0 skipped.
- [ ] **Step 3:** Run `update.ps1` against a schema created from the original scripts with the demo data; compare row counts of every original table before and after. Expected: identical.
- [ ] **Step 4:** Commit.

### Task 5: Real login and employee records in the app

**Files:**
- Create: `Reseau/Commun/conversions.{h,cpp}`, `Reseau/Client/bandeau.{h,cpp}`, `Employes/Comptes/comptedialog.{h,cpp}`, `Employes/Comptes/motdepassedialog.{h,cpp}`, `Employes/Crud/employeerepository_{sql,distant}.cpp`, `Serveur/registre_employes.cpp`
- Modify: `AUREA.pro` (add `Reseau`, drop `Database` and `*_sql.cpp`, add `websockets`, remove `sql`), `main.cpp`, `Employes/Extras/Interface/logindialog.{h,cpp}`, `Employes/Crud/employee.{h,cpp}`, `Employes/Crud/crud_interface.cpp`, `Integration/mainwindow.cpp`
- Delete from the app: `Employes/Extras/Outils/oraclecheck.*`, `oraclemodulecheck.*` (moved to the server)
- Test: `Tests/tst_employes.cpp`

**Interfaces:**
- Produces: `int Employee::version() const`; `QJsonObject versJson(const Employee &)` and `Employee employeDe(const QJsonObject &)`, with matching pairs for every shared class; `class Bandeau : public QFrame`, which shows "Connexion au serveur perdue, reconnexion en cours…" while `Api::enLigne()` is false.

- [ ] **Step 1:** Write failing tests:
  - `allerRetourTexte`: "Élodie d'Arc-Ñuñez", an empty optional field and a date survive add then read.
  - `modificationSimultanee`: two clients load the same record; the first save succeeds, the second gets `Conflit` and the text "Cette fiche a été modifiée par un autre poste. Rechargez-la avant d'enregistrer."
  - `employeNeListePas`: an employee session calling `employes.liste` gets `Interdit`; `profil.lire` returns only their own record.
  - `suppressionConnecte`: deleting a logged-in employee fires `sessionFinie("Votre fiche a été supprimée par l'administrateur.")` on their client.
  - `validationServeur`: an invalid e-mail sent directly to `employes.ajouter` gets `Invalide`.
- [ ] **Step 2:** Implement. Replace `LoginDialog::authenticate` with an asynchronous `connexion.motdepasse`. Keep the animation, the error banner and the three modes. Remove the virtual badge list; "Travail au bureau" stays available only when a reader is connected and the PC is approved.
- [ ] **Step 3:** Add "Compte d'accès" to the employee editor: login, state, create, reset, disable. The temporary password is shown once to the administrator.
- [ ] **Step 4:** Search the client build for `QSqlQuery`, `123456` and `password=`. Expected: no match in the sources it compiles or in `AUREA.exe`.
- [ ] **Step 5:** Start one server and two copies of the app; edit an employee in one, watch the other change. Commit.

### Task 6: Employee activity on the server

**Files:**
- Create: `Employes/Suivi/Donnees/activitystore_{sql,distant}.cpp`, `Employes/Metier/pointage_{sql,distant}.cpp`, `Employes/Metier/affectation_{sql,distant}.cpp`, `Employes/Arduino/badgeservice_{sql,distant}.cpp`, `Serveur/registre_activite.cpp`
- Modify: `activitystore.h` (`bool WorkSession::enLigne`), `companylink.{h,cpp}`, `employeedesk.cpp`, `submitdialog.cpp`, `reviewboard.cpp`, `activityboard.cpp`, `passagefeed.cpp`, `heures.cpp`, `badgepage.cpp`, `employeespage.cpp`, `assistantdata.cpp`, `main.cpp`
- Remove from the build: `Employes/Extras/Outils/companysimulator.*`
- Test: `Tests/tst_activite.cpp`

**Decisions:**
- `WorkSession::lost()` becomes `!ended() && !enLigne`; the server fills `enLigne` from `Presence`.
- Assignments are the open rows of `taches_employe`; the load is `min(100, base + sum)`. `CompanyLink` no longer copies between two stores.
- Opening a work session records the arrival; closing it records the departure and pause, in the same transaction.
- Counters are sent as totals, never as differences, and the server never lets one decrease.
- One work session per employee: a second PC gets `Conflit` while the first is connected.
- The employee's data is read again when an event arrives. The one-second timers stay only for clocks and animations.

- [ ] **Step 1:** Write failing tests:
  - `depotVuParAdmin`: an employee submits a task; the administrator's client receives `taches` and `aRevoir` contains it, within 1 s and without a refresh call.
  - `deuxAdminsUneRevue`: two administrators review the same submission; one succeeds, the other gets `Conflit` with "Ce dépôt a déjà été traité.".
  - `tacheDAutrui`: employee 4 submitting employee 3's task gets `Introuvable`.
  - `coupureDixMinutes`: 600 s of work counted offline, then reconnection and one save: total work is exactly the client's total, in one session row.
  - `horlogeDecalee`: a client whose clock is one hour ahead still appears online, in today's list, with the server's login time.
  - `pieceJointe`: a 9 MB PDF comes back byte for byte; an 11 MB file and a renamed `.exe` get `Invalide`; another employee gets `Interdit`.
  - `deuxiemePoste`: a second work session gets `Conflit`.
  - `badgeArriveeDepart`: two scans more than 5 s apart give ARRIVEE then DEPART and one attendance row.
- [ ] **Step 2:** Implement until all pass.
- [ ] **Step 3:** Run one administrator and two employee copies. Check arrival, pause, submission, review and forced closing (kill the process) on the dashboard. Commit.

### Task 7: Clients, orders, materials and production

**Files:**
- Create: `_sql` and `_distant` files for `client`, `retouches`, `order`, `releveenv`, `stockmessage`, `materialrepository`, `productionstore`; `Serveur/registre_{clients,commandes,matieres,production}.cpp`
- Modify: `clientspage.cpp`, `orderspage.cpp`, `materialspage.cpp`, `productionpage.cpp`, `taskdialog.cpp`, `devis.cpp`, the class headers (`version()`)
- Test: `Tests/tst_modules.cpp`

**Interfaces:**
- Produces: `void ModulePage::suivre(const QStringList &sujets, std::function<void()> recharger)`: reloads on a matching event, waits while a dialog is open or the page is hidden, and keeps the selected row.

**Decisions:**
- Stock moves use `UPDATE materials SET quantity = quantity + ? WHERE id = ? AND quantity + ? >= 0`; zero rows means "Stock insuffisant pour cette sortie."
- Creating an order from a quote becomes one operation, `commandes.creerDepuisDevis`: order, material lines and stock in a single transaction.

- [ ] **Step 1:** Write failing tests:
  - `deuxSortiesSimultanees`: stock 10, two clients each remove 6 at once: one succeeds, the other is refused, stock is 4.
  - `devisToutOuRien`: a quote whose second material is short creates no order, no line and no stock change.
  - `scoreRecalcule`: adding an order updates the client's score and VIP category, and the event names `clients` and `commandes`.
  - `employeExclu`: every operation of these four modules returns `Interdit` to an employee, looped over `Operations::noms()`.
  - `conflitCommande`: same as `modificationSimultanee`, for an order.
- [ ] **Step 2:** Implement; add `suivre` to the four pages.
- [ ] **Step 3:** Run two administrator copies and check each module's list, edit and statistics pages in both. Commit.

### Task 8: Requests and notifications

**Files:**
- Create: `Employes/Demandes/*`, `Employes/Notifications/*`, `Serveur/registre_demandes.cpp`
- Modify: `employeedesk.cpp` (request button and bell in the top bar), `mainwindow.cpp` (bell in the title bar), `employeespage.cpp` (section "Demandes" with a counter)
- Test: `Tests/tst_demandes.cpp`

**Interfaces:**
- Produces: `enum class TypeDemande { NouvelleTache, Conge, CorrectionHeures }`; `class Demande { int id, employe; TypeDemande type; QDate du, au; QString motif, etat, reponse; QDateTime creee; }`; `void Notifications::creer(int compte, const QString &titre, const QString &texte, const QString &sujet)` on the server.

**Decisions:** notifications go to every administrator for a new request, submission or refused badge, and to the employee for a decision, a review, a new task or a changed profile. "Demander une tâche" creates a `NouvelleTache` request.

- [ ] **Step 1:** Write failing tests:
  - `demandeNotifieAdmin`: creation gives one unread notification per administrator, live and after logging in again.
  - `decisionUnique`: the second decision on a request gets `Conflit`.
  - `reponseVueParEmploye`: refusing with a reason notifies the employee with that text.
  - `congeInverse`: an end date before the start date gets `Invalide`.
  - `pasDeDoublon`: a retried creation gives one request and one notification.
- [ ] **Step 2:** Implement; check both windows at 1180×720 and full screen. Commit.

### Task 9: Setup, packaging and full test

**Files:**
- Create: `Server.bat`, `server.ps1`, `Package.bat`, `package.ps1`, `docs/INSTALLATION.md`, `Tests/scenario.ps1`
- Modify: `run.ps1` (no Oracle step on client PCs)

- [ ] **Step 1:** `server.ps1` builds the server, creates the certificate, writes `serveur.local.ini` readable only by the current Windows user, prints the client settings, and offers the private-network firewall rule as a separate confirmed step.
- [ ] **Step 2:** `package.ps1` uses `windeployqt` to produce `dist\AUREA-Client`, which runs on a PC without Qt. Check it by running it with Qt removed from `PATH`.
- [ ] **Step 3:** `scenario.ps1` starts the server, one administrator and five employee test clients doing 200 operations each at once. Expected: 0 errors other than announced conflicts, equal totals in the database and on every client, and no lost or repeated event.
- [ ] **Step 4:** Restart the server and every client; compare all lists with those before the restart. Expected: identical.
- [ ] **Step 5:** Run the ten steps of the request's section 11 with separate copies of the packaged app on this PC and record the result of each in `docs/INSTALLATION.md`.
- [ ] **Step 6:** With the user, repeat them on two or more physical PCs. Until then the document says "not yet tested on separate computers".
- [ ] **Step 7:** Independent review of the whole change, fix what it finds, final commit.

## What only the user can do

- Install Oracle on the server PC and choose its passwords (before Task 4), or give access to an existing test database.
- Approve the Windows firewall rule on the server PC.
- Run the final check on separate computers (Task 9, step 6).
