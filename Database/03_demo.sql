WHENEVER SQLERROR EXIT FAILURE ROLLBACK
SET DEFINE OFF

DECLARE
  PROCEDURE add_emp(p_name VARCHAR2, p_email VARCHAR2, p_position VARCHAR2, p_specialty VARCHAR2,
                    p_hired DATE, p_available NUMBER, p_load NUMBER) IS
  BEGIN
    INSERT INTO employees(id, name, email, position, specialty, hired, available, base_load)
    SELECT (SELECT COALESCE(MAX(id), 0) + 1 FROM employees),
           p_name, p_email, p_position, p_specialty, p_hired, p_available, p_load
    FROM dual
    WHERE NOT EXISTS (SELECT 1 FROM employees WHERE UPPER(email) = UPPER(p_email));
  END;
BEGIN
  add_emp('Sarah Ben Ali',    'sarah.benali@demo.invalid',    'Couturier',           'Couture haute précision', DATE '2019-03-11', 1, 35);
  add_emp('Nour Hammami',     'nour.hammami@demo.invalid',    'Brodeur',             'Broderie main',           DATE '2020-09-01', 1, 20);
  add_emp('Youssef Trabelsi', 'youssef.trabelsi@demo.invalid','Chef d''atelier',     'Contrôle qualité',        DATE '2015-01-19', 1, 60);
  add_emp('Amira Gharbi',     'amira.gharbi@demo.invalid',    'Modéliste',           'Patronage',               DATE '2018-06-04', 1, 45);
  add_emp('Karim Jaziri',     'karim.jaziri@demo.invalid',    'Coupeur',             'Patronage',               DATE '2021-02-15', 1, 10);
  add_emp('Leila Mansour',    'leila.mansour@demo.invalid',   'Finisseur',           'Finitions',               DATE '2022-10-03', 1, 0);
  add_emp('Mehdi Bouazizi',   'mehdi.bouazizi@demo.invalid',  'Couturier',           'Drapé et moulage',        DATE '2017-04-24', 1, 95);
  add_emp('Ines Chaabane',    'ines.chaabane@demo.invalid',   'Responsable qualité', 'Contrôle qualité',        DATE '2016-11-07', 1, 50);
  add_emp('Rania Sassi',      'rania.sassi@demo.invalid',     'Brodeur',             'Broderie main',           DATE '2023-05-22', 0, 30);
  add_emp('Walid Khelifi',    'walid.khelifi@demo.invalid',   'Coupeur',             'Couture haute précision', DATE '2020-01-13', 1, 70);
  add_emp('Salma Dridi',      'salma.dridi@demo.invalid',     'Modéliste',           'Drapé et moulage',        DATE '2024-02-05', 1, 15);
  add_emp('Hichem Ayari',     'hichem.ayari@demo.invalid',    'Finisseur',           'Finitions',               DATE '2021-08-30', 0, 90);
  add_emp('Olfa Mejri',       'olfa.mejri@demo.invalid',      'Couturier',           'Couture haute précision', DATE '2025-03-17', 1, 25);
  add_emp('Tarek Zouari',     'tarek.zouari@demo.invalid',    'Couturier',           'Finitions',               DATE '2014-09-15', 1, 100);
  add_emp('Dorra Belhadj',    'dorra.belhadj@demo.invalid',   'Modéliste',           'Patronage',               DATE '2022-01-10', 1, 40);
END;
/

INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Leïla Ben Youssef', 'leila.benyoussef@demo.invalid', '+21600000001', '1988-04-12', 'P88 / T68 / H94');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Nadia Karoui', 'nadia.karoui@demo.invalid', '+21600000002', '1992-11-03', 'P92 / T74 / H100');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Sonia Mabrouk', 'sonia.mabrouk@demo.invalid', '+21600000003', '1979-06-25', 'P98 / T80 / H106');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Emna Laabidi', 'emna.laabidi@demo.invalid', '+21600000004', '1995-01-18', 'P84 / T64 / H90');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Hela Bouzid', 'hela.bouzid@demo.invalid', '+21600000005', '1985-09-07', 'P90 / T70 / H96');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Myriam Trabelsi', 'myriam.trabelsi@demo.invalid', '+21600000006', '1990-02-14', 'P94 / T76 / H102');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Asma Jlassi', 'asma.jlassi@demo.invalid', '+21600000007', '1998-07-30', 'P86 / T66 / H92');
INSERT INTO clients(nom, mail, tel, naissance, mensuration) VALUES ('Rim Chebbi', 'rim.chebbi@demo.invalid', '+21600000008', '1982-12-21', 'P102 / T86 / H110');

INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (1, TO_CHAR(SYSDATE - 9, 'YYYY-MM-DD'), 88, 68, 94, 39, 59, 164);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (2, TO_CHAR(SYSDATE - 18, 'YYYY-MM-DD'), 92, 74, 100, 40, 60, 166);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (3, TO_CHAR(SYSDATE - 27, 'YYYY-MM-DD'), 98, 80, 106, 41, 61, 168);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (4, TO_CHAR(SYSDATE - 36, 'YYYY-MM-DD'), 84, 64, 90, 38, 62, 170);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (5, TO_CHAR(SYSDATE - 45, 'YYYY-MM-DD'), 90, 70, 96, 39, 58, 172);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (6, TO_CHAR(SYSDATE - 54, 'YYYY-MM-DD'), 94, 76, 102, 40, 59, 174);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (7, TO_CHAR(SYSDATE - 63, 'YYYY-MM-DD'), 86, 66, 92, 41, 60, 176);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (8, TO_CHAR(SYSDATE - 72, 'YYYY-MM-DD'), 102, 86, 110, 38, 61, 178);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (2, TO_CHAR(SYSDATE - 150, 'YYYY-MM-DD'), 88, 70.5, 96, 40, 60, 166);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (3, TO_CHAR(SYSDATE - 170, 'YYYY-MM-DD'), 98.5, 80.5, 107, 41, 61, 168);
INSERT INTO mesures(client_id, date_mesure, poitrine, taille, hanches, epaules, manche, hauteur) VALUES (5, TO_CHAR(SYSDATE - 160, 'YYYY-MM-DD'), 92.5, 72, 98.5, 39, 58, 172);

INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Soie duchesse', 'Tissu', 'Ivoire', 42, 15, 'm', 68, 'Soieries de Lyon', 'L-2026-014');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Satin de soie', 'Tissu', 'Noir', 8, 12, 'm', 52, 'Soieries de Lyon', 'L-2026-016');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Dentelle de Calais', 'Dentelle', 'Blanc cassé', 25, 10, 'm', 120, 'Maison Solstiss', 'L-2026-021');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Organza', 'Tissu', 'Champagne', 30, 10, 'm', 38, 'Soieries de Lyon', 'L-2026-009');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Laine bouclée', 'Tissu', 'Bordeaux', 18, 8, 'm', 55, 'Lainières d''Italie', 'L-2026-017');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Doublure viscose', 'Tissu', 'Beige', 60, 20, 'm', 12, 'Textiles du Cap Bon', 'L-2026-005');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Fil d''or', 'Fil', 'Or', 6, 8, 'bobine', 14.5, 'Passementerie Royale', 'L-2026-030');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Perles de nacre', 'Perles', 'Nacre', 40, 10, 'pièce', 22, 'Perlerie d''Orient', 'L-2026-027');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Boutons nacre', 'Mercerie', 'Nacre', 15, 6, 'pièce', 12, 'Passementerie Royale', 'L-2026-031');
INSERT INTO materials(name, type, color, quantity, minimum, unit, price, supplier, lot) VALUES ('Fermeture invisible', 'Mercerie', 'Noir', 40, 50, 'pièce', 2.8, 'Mercerie Centrale', 'L-2026-002');

INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 170, 1, 'Robe de mariée sirène', 5200, 1500, TRUNC(SYSDATE) - 120, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 140, 3, 'Caftan brodé main', 3400, 1000, TRUNC(SYSDATE) - 95, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 118, 2, 'Tailleur haute couture', 2800, 800, TRUNC(SYSDATE) - 80, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 95, 5, 'Robe de soirée drapée', 2100, 600, TRUNC(SYSDATE) - 60, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 70, 4, 'Manteau en laine bouclée', 1900, 500, TRUNC(SYSDATE) - 40, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 55, 6, 'Ensemble cérémonie', 2600, 800, TRUNC(SYSDATE) - 25, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 38, 1, 'Robe fourreau satin', 1750, 500, TRUNC(SYSDATE) - 10, 'Livrée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 30, 7, 'Jupe plissée soie', 980, 300, TRUNC(SYSDATE) - 3, 'Terminée');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 22, 2, 'Robe de mariée princesse', 6100, 2000, TRUNC(SYSDATE) - 4, 'En cours');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 16, 8, 'Caftan brodé main', 3900, 1200, TRUNC(SYSDATE) + 1, 'En cours');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 12, 3, 'Tailleur haute couture', 3100, 900, TRUNC(SYSDATE) + 2, 'En attente');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 9, 5, 'Robe de soirée drapée', 2450, 700, TRUNC(SYSDATE) + 6, 'En attente');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 6, 4, 'Manteau en laine bouclée', 2200, 600, TRUNC(SYSDATE) + 12, 'En cours');
INSERT INTO commandes(date_commande, client_id, modele, montant, acompte, date_livraison, statut) VALUES (TRUNC(SYSDATE) - 2, 6, 'Ensemble cérémonie', 2750, 800, TRUNC(SYSDATE) + 25, 'En attente');

INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (9, 1, 9);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (9, 3, 4);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (10, 7, 2);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (10, 8, 20);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (11, 5, 4);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (12, 2, 6);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (13, 5, 5);
INSERT INTO commande_matieres(commande_id, matiere_id, quantite) VALUES (14, 4, 6);

INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (9, 'Couture haute précision', 1, TRUNC(SYSDATE) - 6, TRUNC(SYSDATE) + 3, 'Haute', 55);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (9, 'Broderie main', 2, TRUNC(SYSDATE) - 3, TRUNC(SYSDATE) + 2, 'Haute', 15);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (10, 'Broderie main', 2, TRUNC(SYSDATE) - 9, TRUNC(SYSDATE) - 2, 'Haute', 60);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (10, 'Finitions', 6, TRUNC(SYSDATE) - 1, TRUNC(SYSDATE) + 1, 'Haute', 20);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (11, 'Patronage', 4, TRUNC(SYSDATE) - 12, TRUNC(SYSDATE) - 5, 'Moyenne', 100);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (12, 'Drapé et moulage', 11, TRUNC(SYSDATE) + 0, TRUNC(SYSDATE) + 5, 'Moyenne', 20);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (13, 'Contrôle qualité', 8, TRUNC(SYSDATE) + 2, TRUNC(SYSDATE) + 10, 'Basse', 0);
INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement) VALUES (14, 'Patronage', 5, TRUNC(SYSDATE) + 3, TRUNC(SYSDATE) + 12, 'Basse', 0);

UPDATE clients c SET score = (SELECT FLOOR(NVL(SUM(montant), 0) / 100) + 10 * COUNT(*) FROM commandes o WHERE o.client_id = c.id);
UPDATE clients SET categorie = 'VIP' WHERE score >= 100;
COMMIT;
