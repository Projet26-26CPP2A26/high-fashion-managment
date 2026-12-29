-- ============================================================================
-- AUREA - BASE D'INTEGRATION (modele physique commun de l'equipe)
-- Tables : clients, employees, commandes, production, necessite + materials (deja creee par 01_schema.sql)
-- Executer connecte en tant que IYED apres 01_schema.sql :  @03_integration.sql  (F5 dans SQL Developer)
-- Source des tables : AUREA_Atelier/oracle/01_schema.sql ; ici on ajoute sequence + declencheur par table
-- (Oracle 11g : pas de colonne IDENTITY). necessite a une cle composee : pas de sequence.
-- ============================================================================

CREATE TABLE clients (
  id          NUMBER(10)          NOT NULL,
  nom         VARCHAR2(200 CHAR)  NOT NULL,
  mail        VARCHAR2(200 CHAR)  NOT NULL,
  tel         VARCHAR2(50 CHAR)   NOT NULL,
  naissance   DATE,
  mensuration VARCHAR2(200 CHAR),
  categorie   VARCHAR2(30 CHAR)   DEFAULT 'Standard',
  score       NUMBER(10)          DEFAULT 0,
  CONSTRAINT pk_clients PRIMARY KEY (id)
);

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
  CONSTRAINT ck_employees_available CHECK (available IN (0,1)),
  CONSTRAINT ck_employees_base_load CHECK (base_load BETWEEN 0 AND 100)
);

CREATE TABLE commandes (
  id             NUMBER(10)          NOT NULL,
  date_commande  DATE                NOT NULL,
  client_id      NUMBER(10)          NOT NULL,
  modele         VARCHAR2(200 CHAR)  NOT NULL,
  montant        NUMBER(12,2)        DEFAULT 0,
  acompte        NUMBER(12,2)        DEFAULT 0,
  date_livraison DATE                NOT NULL,
  statut         VARCHAR2(30 CHAR)   DEFAULT 'En attente' NOT NULL,
  CONSTRAINT pk_commandes PRIMARY KEY (id),
  CONSTRAINT fk_commandes_client FOREIGN KEY (client_id) REFERENCES clients(id) ON DELETE CASCADE
);

CREATE TABLE production (
  id              NUMBER(10)         NOT NULL,
  id_commande     NUMBER(10)         NOT NULL,
  etape           VARCHAR2(100 CHAR) NOT NULL,
  id_employe      NUMBER(10),
  date_debut      DATE               NOT NULL,
  date_fin_prevue DATE               NOT NULL,
  priorite        VARCHAR2(10 CHAR)  NOT NULL,
  avancement      NUMBER(3)          NOT NULL,
  CONSTRAINT pk_production PRIMARY KEY (id),
  CONSTRAINT ck_production_priorite CHECK (priorite IN ('Haute','Moyenne','Basse')),
  CONSTRAINT ck_production_avancement CHECK (avancement BETWEEN 0 AND 100),
  CONSTRAINT fk_production_commande FOREIGN KEY (id_commande) REFERENCES commandes(id) ON DELETE CASCADE,
  CONSTRAINT fk_production_employe FOREIGN KEY (id_employe) REFERENCES employees(id) ON DELETE CASCADE
);

CREATE TABLE necessite (
  id_production NUMBER(10)    NOT NULL,
  id_matiere    NUMBER(10)    NOT NULL,
  quantite      NUMBER(12,2)  NOT NULL,
  CONSTRAINT pk_necessite PRIMARY KEY (id_production, id_matiere),
  CONSTRAINT ck_necessite_quantite CHECK (quantite > 0),
  CONSTRAINT fk_necessite_production FOREIGN KEY (id_production) REFERENCES production(id) ON DELETE CASCADE,
  CONSTRAINT fk_necessite_matiere FOREIGN KEY (id_matiere) REFERENCES materials(id) ON DELETE CASCADE
);

CREATE SEQUENCE seq_clients START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_clients_bi
BEFORE INSERT ON clients FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_clients.NEXTVAL INTO :NEW.id FROM dual;
END;
/
CREATE SEQUENCE seq_employees START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_employees_bi
BEFORE INSERT ON employees FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_employees.NEXTVAL INTO :NEW.id FROM dual;
END;
/
CREATE SEQUENCE seq_commandes START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_commandes_bi
BEFORE INSERT ON commandes FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_commandes.NEXTVAL INTO :NEW.id FROM dual;
END;
/
CREATE SEQUENCE seq_production START WITH 1 INCREMENT BY 1 NOCACHE;
CREATE OR REPLACE TRIGGER trg_production_bi
BEFORE INSERT ON production FOR EACH ROW
WHEN (NEW.id IS NULL)
BEGIN
  SELECT seq_production.NEXTVAL INTO :NEW.id FROM dual;
END;
/

COMMIT;
