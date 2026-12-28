ALTER SESSION SET deferred_segment_creation = FALSE;
WHENEVER SQLERROR EXIT FAILURE ROLLBACK

CREATE TABLE employees (
  id        NUMBER(10)          NOT NULL,
  name      VARCHAR2(120 CHAR)  NOT NULL,
  email     VARCHAR2(180 CHAR)  NOT NULL,
  position  VARCHAR2(100 CHAR)  NOT NULL,
  specialty VARCHAR2(100 CHAR)  NOT NULL,
  hired     DATE                NOT NULL,
  available NUMBER(1)           NOT NULL,
  base_load NUMBER(3)           NOT NULL,
  CONSTRAINT pk_employees PRIMARY KEY (id),
  CONSTRAINT ck_employees_available CHECK (available IN (0, 1)),
  CONSTRAINT ck_employees_load CHECK (base_load BETWEEN 0 AND 100)
);
CREATE SEQUENCE seq_employees START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_employees
BEFORE INSERT ON employees FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_employees.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE employee_badges (
  uid_badge   VARCHAR2(20 CHAR) NOT NULL,
  employee_id NUMBER(10)        NOT NULL,
  CONSTRAINT pk_employee_badges PRIMARY KEY (uid_badge),
  CONSTRAINT uq_employee_badges UNIQUE (employee_id),
  CONSTRAINT fk_employee_badges FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE CASCADE
);

CREATE TABLE badge_scans (
  id          NUMBER(10)        NOT NULL,
  uid_badge   VARCHAR2(20 CHAR) NOT NULL,
  employee_id NUMBER(10),
  sens        VARCHAR2(10 CHAR) NOT NULL,
  date_scan   DATE DEFAULT SYSDATE NOT NULL,
  CONSTRAINT pk_badge_scans PRIMARY KEY (id),
  CONSTRAINT ck_badge_scans CHECK (sens IN ('ARRIVEE', 'DEPART', 'REFUSE')),
  CONSTRAINT fk_badge_scans FOREIGN KEY (employee_id) REFERENCES employees(id) ON DELETE SET NULL
);
CREATE SEQUENCE seq_badge_scans START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_badge_scans
BEFORE INSERT ON badge_scans FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_badge_scans.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE clients (
  id          NUMBER(10)          NOT NULL,
  nom         VARCHAR2(100 CHAR)  NOT NULL,
  mail        VARCHAR2(180 CHAR),
  tel         VARCHAR2(20 CHAR),
  naissance   VARCHAR2(10 CHAR),
  mensuration VARCHAR2(100 CHAR),
  categorie   VARCHAR2(10 CHAR) DEFAULT 'Standard' NOT NULL,
  score       NUMBER(10) DEFAULT 0 NOT NULL,
  CONSTRAINT pk_clients PRIMARY KEY (id),
  CONSTRAINT uq_clients_mail UNIQUE (mail),
  CONSTRAINT ck_clients_categorie CHECK (categorie IN ('Standard', 'VIP'))
);
CREATE SEQUENCE seq_clients START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_clients
BEFORE INSERT ON clients FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_clients.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE mesures (
  id          NUMBER(10)        NOT NULL,
  client_id   NUMBER(10)        NOT NULL,
  date_mesure VARCHAR2(10 CHAR) NOT NULL,
  poitrine    NUMBER(5,1),
  taille      NUMBER(5,1),
  hanches     NUMBER(5,1),
  epaules     NUMBER(5,1),
  manche      NUMBER(5,1),
  hauteur     NUMBER(5,1),
  CONSTRAINT pk_mesures PRIMARY KEY (id),
  CONSTRAINT fk_mesures_client FOREIGN KEY (client_id) REFERENCES clients(id) ON DELETE CASCADE
);
CREATE SEQUENCE seq_mesures START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_mesures
BEFORE INSERT ON mesures FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_mesures.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE commandes (
  id             NUMBER(10)          NOT NULL,
  client_id      NUMBER(10)          NOT NULL,
  modele         VARCHAR2(120 CHAR)  NOT NULL,
  montant        NUMBER(12,2) DEFAULT 0 NOT NULL,
  acompte        NUMBER(12,2) DEFAULT 0 NOT NULL,
  date_commande  DATE DEFAULT TRUNC(SYSDATE) NOT NULL,
  date_livraison DATE                NOT NULL,
  statut         VARCHAR2(20 CHAR) DEFAULT 'En attente' NOT NULL,
  CONSTRAINT pk_commandes PRIMARY KEY (id),
  CONSTRAINT ck_commandes_statut CHECK (statut IN ('En attente', 'En cours', 'Terminée', 'Livrée')),
  CONSTRAINT ck_commandes_montant CHECK (montant >= 0 AND acompte BETWEEN 0 AND montant),
  CONSTRAINT fk_commandes_client FOREIGN KEY (client_id) REFERENCES clients(id) ON DELETE CASCADE
);
CREATE SEQUENCE seq_commandes START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_commandes
BEFORE INSERT ON commandes FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_commandes.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE materials (
  id       NUMBER(10)          NOT NULL,
  name     VARCHAR2(120 CHAR)  NOT NULL,
  type     VARCHAR2(100 CHAR)  NOT NULL,
  color    VARCHAR2(60 CHAR)   NOT NULL,
  quantity NUMBER(12,2)        NOT NULL,
  minimum  NUMBER(12,2)        NOT NULL,
  unit     VARCHAR2(20 CHAR)   NOT NULL,
  price    NUMBER(12,2)        NOT NULL,
  supplier VARCHAR2(120 CHAR)  NOT NULL,
  lot      VARCHAR2(80 CHAR)   NOT NULL,
  CONSTRAINT pk_materials PRIMARY KEY (id),
  CONSTRAINT uq_materials_lot UNIQUE (lot),
  CONSTRAINT ck_materials_values CHECK (quantity >= 0 AND minimum >= 0 AND price >= 0)
);
CREATE SEQUENCE seq_materials START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_materials
BEFORE INSERT ON materials FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_materials.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE commande_matieres (
  id          NUMBER(10)   NOT NULL,
  commande_id NUMBER(10)   NOT NULL,
  matiere_id  NUMBER(10)   NOT NULL,
  quantite    NUMBER(12,2) NOT NULL,
  CONSTRAINT pk_commande_matieres PRIMARY KEY (id),
  CONSTRAINT ck_commande_matieres CHECK (quantite > 0),
  CONSTRAINT fk_cm_commande FOREIGN KEY (commande_id) REFERENCES commandes(id) ON DELETE CASCADE,
  CONSTRAINT fk_cm_matiere FOREIGN KEY (matiere_id) REFERENCES materials(id) ON DELETE CASCADE
);
CREATE SEQUENCE seq_commande_matieres START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_commande_matieres
BEFORE INSERT ON commande_matieres FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_commande_matieres.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE releves_env (
  id          NUMBER(10)  NOT NULL,
  temperature NUMBER(5,1) NOT NULL,
  humidite    NUMBER(5,1) NOT NULL,
  lumiere     NUMBER(5)   NOT NULL,
  date_releve DATE DEFAULT SYSDATE NOT NULL,
  CONSTRAINT pk_releves_env PRIMARY KEY (id)
);
CREATE SEQUENCE seq_releves_env START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_releves_env
BEFORE INSERT ON releves_env FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_releves_env.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE TABLE tache (
  id              NUMBER(10)         NOT NULL,
  id_commande     NUMBER(10)         NOT NULL,
  etape           VARCHAR2(100 CHAR) NOT NULL,
  id_employe      NUMBER(10),
  date_debut      DATE               NOT NULL,
  date_fin_prevue DATE               NOT NULL,
  priorite        VARCHAR2(10 CHAR)  NOT NULL,
  avancement      NUMBER(3) DEFAULT 0 NOT NULL,
  CONSTRAINT pk_tache PRIMARY KEY (id),
  CONSTRAINT ck_tache_priorite CHECK (priorite IN ('Haute', 'Moyenne', 'Basse')),
  CONSTRAINT ck_tache_avancement CHECK (avancement BETWEEN 0 AND 100),
  CONSTRAINT ck_tache_dates CHECK (date_fin_prevue >= date_debut),
  CONSTRAINT fk_tache_commande FOREIGN KEY (id_commande) REFERENCES commandes(id) ON DELETE CASCADE,
  CONSTRAINT fk_tache_employe FOREIGN KEY (id_employe) REFERENCES employees(id) ON DELETE SET NULL
);
CREATE SEQUENCE seq_tache START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_tache
BEFORE INSERT ON tache FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_tache.NEXTVAL INTO :NEW.id FROM dual;
END;
/

CREATE INDEX idx_scans_employee ON badge_scans(employee_id, date_scan);
CREATE INDEX idx_mesures_client ON mesures(client_id);
CREATE INDEX idx_commandes_client ON commandes(client_id);
CREATE INDEX idx_tache_commande ON tache(id_commande);
CREATE INDEX idx_tache_employe ON tache(id_employe);
CREATE INDEX idx_cm_commande ON commande_matieres(commande_id);
CREATE INDEX idx_cm_matiere ON commande_matieres(matiere_id);
