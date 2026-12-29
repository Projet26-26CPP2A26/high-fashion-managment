WHENEVER SQLERROR EXIT FAILURE ROLLBACK
SET DEFINE OFF

-- Ajoute les tables partagées. Relançable : ce qui existe déjà est laissé tel quel.
DECLARE
  PROCEDURE faire(instruction VARCHAR2) IS
    existe EXCEPTION;
    colonne EXCEPTION;
    PRAGMA EXCEPTION_INIT(existe, -955);
    PRAGMA EXCEPTION_INIT(colonne, -1430);
  BEGIN
    EXECUTE IMMEDIATE instruction;
  EXCEPTION
    WHEN existe OR colonne THEN NULL;
  END;
BEGIN
  EXECUTE IMMEDIATE 'ALTER SESSION SET deferred_segment_creation = FALSE';

  faire('ALTER TABLE employees ADD (version NUMBER(10) DEFAULT 1 NOT NULL)');
  faire('ALTER TABLE clients ADD (version NUMBER(10) DEFAULT 1 NOT NULL)');
  faire('ALTER TABLE commandes ADD (version NUMBER(10) DEFAULT 1 NOT NULL)');
  faire('ALTER TABLE materials ADD (version NUMBER(10) DEFAULT 1 NOT NULL)');
  faire('ALTER TABLE tache ADD (version NUMBER(10) DEFAULT 1 NOT NULL)');

  faire('CREATE TABLE comptes (
    id          NUMBER(10)        NOT NULL,
    identifiant VARCHAR2(60 CHAR) NOT NULL,
    role        VARCHAR2(10 CHAR) NOT NULL,
    employee_id NUMBER(10),
    sel         VARCHAR2(64 CHAR) NOT NULL,
    hache       VARCHAR2(128 CHAR) NOT NULL,
    iterations  NUMBER(10)        NOT NULL,
    temporaire  NUMBER(1) DEFAULT 1 NOT NULL,
    actif       NUMBER(1) DEFAULT 1 NOT NULL,
    cree_le     DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT pk_comptes PRIMARY KEY (id),
    CONSTRAINT uq_comptes_identifiant UNIQUE (identifiant),
    CONSTRAINT uq_comptes_employe UNIQUE (employee_id),
    CONSTRAINT ck_comptes_minuscules CHECK (identifiant = LOWER(identifiant)),
    CONSTRAINT ck_comptes_role CHECK (role IN (''ADMIN'', ''EMPLOYE'')),
    CONSTRAINT ck_comptes_lien CHECK (role = ''ADMIN'' OR employee_id IS NOT NULL),
    CONSTRAINT ck_comptes_etat CHECK (temporaire IN (0, 1) AND actif IN (0, 1)),
    CONSTRAINT fk_comptes_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_comptes NOCACHE');

  faire('CREATE TABLE connexions (
    id        NUMBER(10)         NOT NULL,
    jeton     VARCHAR2(64 CHAR)  NOT NULL,
    compte_id NUMBER(10)         NOT NULL,
    poste     VARCHAR2(120 CHAR),
    ouverte   DATE               NOT NULL,
    vue       DATE               NOT NULL,
    expire    DATE               NOT NULL,
    CONSTRAINT pk_connexions PRIMARY KEY (id),
    CONSTRAINT uq_connexions_jeton UNIQUE (jeton),
    CONSTRAINT fk_connexions_compte FOREIGN KEY (compte_id) REFERENCES comptes(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_connexions NOCACHE');
  faire('CREATE INDEX idx_connexions_compte ON connexions(compte_id)');

  faire('CREATE TABLE postes (
    id          NUMBER(10)         NOT NULL,
    nom         VARCHAR2(120 CHAR) NOT NULL,
    cle         VARCHAR2(64 CHAR)  NOT NULL,
    approuve_le DATE               NOT NULL,
    CONSTRAINT pk_postes PRIMARY KEY (id),
    CONSTRAINT uq_postes_cle UNIQUE (cle))');
  faire('CREATE SEQUENCE seq_postes NOCACHE');

  faire('CREATE TABLE seances_travail (
    id          NUMBER(10)         NOT NULL,
    employee_id NUMBER(10)         NOT NULL,
    tache       VARCHAR2(200 CHAR),
    etat        VARCHAR2(60 CHAR),
    debut       DATE               NOT NULL,
    vue         DATE               NOT NULL,
    fin         DATE,
    motif_fin   VARCHAR2(200 CHAR),
    travail     NUMBER(10) DEFAULT 0 NOT NULL,
    pause       NUMBER(10) DEFAULT 0 NOT NULL,
    inactif     NUMBER(10) DEFAULT 0 NOT NULL,
    hors_poste  NUMBER(10) DEFAULT 0 NOT NULL,
    via         VARCHAR2(40 CHAR),
    CONSTRAINT pk_seances_travail PRIMARY KEY (id),
    CONSTRAINT fk_seances_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_seances_travail NOCACHE');
  faire('CREATE INDEX idx_seances_employe ON seances_travail(employee_id, debut)');

  faire('CREATE TABLE taches_employe (
    id            NUMBER(10)          NOT NULL,
    employee_id   NUMBER(10)          NOT NULL,
    titre         VARCHAR2(200 CHAR)  NOT NULL,
    specialite    VARCHAR2(100 CHAR),
    details       VARCHAR2(2000 CHAR),
    etapes        VARCHAR2(2000 CHAR),
    etapes_faites NUMBER(10) DEFAULT 0 NOT NULL,
    prevu         NUMBER(10) DEFAULT 0 NOT NULL,
    passe         NUMBER(10) DEFAULT 0 NOT NULL,
    charge        NUMBER(3) DEFAULT 0 NOT NULL,
    etat          NUMBER(1) DEFAULT 0 NOT NULL,
    note          VARCHAR2(2000 CHAR),
    retour        VARCHAR2(2000 CHAR),
    evaluation    NUMBER(1) DEFAULT 0 NOT NULL,
    creee_le      DATE DEFAULT SYSDATE NOT NULL,
    finie_le      DATE,
    CONSTRAINT pk_taches_employe PRIMARY KEY (id),
    CONSTRAINT ck_taches_employe_etat CHECK (etat BETWEEN 0 AND 4),
    CONSTRAINT ck_taches_employe_eval CHECK (evaluation BETWEEN 0 AND 5),
    CONSTRAINT fk_taches_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_taches_employe NOCACHE');
  faire('CREATE INDEX idx_taches_employe ON taches_employe(employee_id, etat)');

  faire('CREATE TABLE depots (
    id        NUMBER(10)         NOT NULL,
    tache_id  NUMBER(10)         NOT NULL,
    nom       VARCHAR2(200 CHAR) NOT NULL,
    taille    NUMBER(10)         NOT NULL,
    contenu   BLOB               NOT NULL,
    depose_le DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT pk_depots PRIMARY KEY (id),
    CONSTRAINT fk_depots_tache FOREIGN KEY (tache_id) REFERENCES taches_employe(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_depots NOCACHE');
  faire('CREATE INDEX idx_depots_tache ON depots(tache_id)');

  faire('CREATE TABLE pointages (
    employee_id NUMBER(10)       NOT NULL,
    jour        DATE             NOT NULL,
    arrivee     VARCHAR2(5 CHAR) NOT NULL,
    depart      VARCHAR2(5 CHAR),
    pause       NUMBER(5) DEFAULT 0 NOT NULL,
    note_le     DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT pk_pointages PRIMARY KEY (employee_id, jour),
    CONSTRAINT fk_pointages_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE)');

  faire('CREATE TABLE journal (
    id          NUMBER(10)          NOT NULL,
    le          DATE                NOT NULL,
    employee_id NUMBER(10),
    qui         VARCHAR2(120 CHAR),
    texte       VARCHAR2(1000 CHAR) NOT NULL,
    CONSTRAINT pk_journal PRIMARY KEY (id),
    CONSTRAINT fk_journal_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE SET NULL)');
  faire('CREATE SEQUENCE seq_journal NOCACHE');
  faire('CREATE INDEX idx_journal_le ON journal(le)');

  faire('CREATE TABLE passages (
    id          NUMBER(10)         NOT NULL,
    le          DATE               NOT NULL,
    employee_id NUMBER(10),
    qui         VARCHAR2(120 CHAR),
    libelle     VARCHAR2(200 CHAR),
    via         VARCHAR2(40 CHAR),
    genre       VARCHAR2(20 CHAR),
    detail      VARCHAR2(400 CHAR),
    CONSTRAINT pk_passages PRIMARY KEY (id),
    CONSTRAINT fk_passages_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE SET NULL)');
  faire('CREATE SEQUENCE seq_passages NOCACHE');
  faire('CREATE INDEX idx_passages_le ON passages(le)');

  faire('CREATE TABLE parametres (
    nom    VARCHAR2(60 CHAR) NOT NULL,
    valeur VARCHAR2(1000 CHAR),
    CONSTRAINT pk_parametres PRIMARY KEY (nom))');

  faire('CREATE TABLE demandes (
    id          NUMBER(10)          NOT NULL,
    employee_id NUMBER(10)          NOT NULL,
    type        VARCHAR2(20 CHAR)   NOT NULL,
    du          DATE,
    au          DATE,
    motif       VARCHAR2(1000 CHAR),
    etat        VARCHAR2(10 CHAR) DEFAULT ''ATTENTE'' NOT NULL,
    reponse     VARCHAR2(1000 CHAR),
    creee_le    DATE                NOT NULL,
    decidee_le  DATE,
    decidee_par NUMBER(10),
    CONSTRAINT pk_demandes PRIMARY KEY (id),
    CONSTRAINT ck_demandes_type CHECK (type IN (''TACHE'', ''CONGE'', ''HEURES'')),
    CONSTRAINT ck_demandes_etat CHECK (etat IN (''ATTENTE'', ''ACCEPTEE'', ''REFUSEE'')),
    CONSTRAINT ck_demandes_dates CHECK (au IS NULL OR au >= du),
    CONSTRAINT fk_demandes_employe FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE,
    CONSTRAINT fk_demandes_compte FOREIGN KEY (decidee_par) REFERENCES comptes(id) ON DELETE SET NULL)');
  faire('CREATE SEQUENCE seq_demandes NOCACHE');
  faire('CREATE INDEX idx_demandes_employe ON demandes(employee_id)');

  faire('CREATE TABLE notifications (
    id        NUMBER(10)          NOT NULL,
    compte_id NUMBER(10)          NOT NULL,
    titre     VARCHAR2(200 CHAR)  NOT NULL,
    texte     VARCHAR2(1000 CHAR),
    sujet     VARCHAR2(30 CHAR),
    creee_le  DATE                NOT NULL,
    lue_le    DATE,
    CONSTRAINT pk_notifications PRIMARY KEY (id),
    CONSTRAINT fk_notifications_compte FOREIGN KEY (compte_id) REFERENCES comptes(id) ON DELETE CASCADE)');
  faire('CREATE SEQUENCE seq_notifications NOCACHE');
  faire('CREATE INDEX idx_notifications_compte ON notifications(compte_id, creee_le)');

  faire('CREATE TABLE requetes_traitees (
    compte_id NUMBER(10)        NOT NULL,
    requete   VARCHAR2(64 CHAR) NOT NULL,
    faite_le  DATE              NOT NULL,
    reponse   VARCHAR2(2000 CHAR),
    CONSTRAINT pk_requetes_traitees PRIMARY KEY (compte_id, requete),
    CONSTRAINT fk_requetes_compte FOREIGN KEY (compte_id) REFERENCES comptes(id) ON DELETE CASCADE)');
END;
/
