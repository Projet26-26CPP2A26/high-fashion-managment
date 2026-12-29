-- ============================================================================
-- AUREA - DONNEES D'EXEMPLE pour la base d'integration (clients, employes, commandes, production, necessite)
-- A executer apres 01_schema.sql et 03_integration.sql, connecte en tant que IYED (F5 dans SQL Developer).
-- Les id sont generes par les sequences ; les matieres sont retrouvees par leur lot (materials doit contenir les 8 exemples).
-- ============================================================================
DECLARE
  c1 NUMBER; c2 NUMBER; c3 NUMBER;
  e1 NUMBER; e2 NUMBER; e3 NUMBER;
  o1 NUMBER; o2 NUMBER; o3 NUMBER;
  p1 NUMBER; p2 NUMBER; p3 NUMBER; p4 NUMBER;
BEGIN
  INSERT INTO clients(nom,mail,tel,naissance,mensuration,categorie,score)
    VALUES('Salma Ben Ali','salma.benali@example.com','20111222',DATE '1994-03-12','Taille 38 / Buste 88','VIP',120) RETURNING id INTO c1;
  INSERT INTO clients(nom,mail,tel,naissance,mensuration,categorie,score)
    VALUES('Nour Trabelsi','nour.trabelsi@example.com','22333444',DATE '1990-07-25','Taille 36 / Buste 84','Standard',35) RETURNING id INTO c2;
  INSERT INTO clients(nom,mail,tel,naissance,mensuration,categorie,score)
    VALUES('Yasmine Gharbi','yasmine.gharbi@example.com','55666777',DATE '1998-11-02','Taille 40 / Buste 92','Fidele',80) RETURNING id INTO c3;

  INSERT INTO employees(name,email,position,specialty,hired,available,base_load)
    VALUES('Amel Haddad','amel.haddad@aurea.example','Couturiere','Robes de mariee',DATE '2021-09-01',1,40) RETURNING id INTO e1;
  INSERT INTO employees(name,email,position,specialty,hired,available,base_load)
    VALUES('Karim Mansouri','karim.mansouri@aurea.example','Coupeur','Coupe et patronage',DATE '2022-02-15',1,60) RETURNING id INTO e2;
  INSERT INTO employees(name,email,position,specialty,hired,available,base_load)
    VALUES('Ines Jlassi','ines.jlassi@aurea.example','Brodeuse','Dentelle et broderie',DATE '2023-05-10',0,20) RETURNING id INTO e3;

  INSERT INTO commandes(date_commande,client_id,modele,montant,acompte,date_livraison,statut)
    VALUES(DATE '2026-10-20',c1,'Robe de soiree ivoire',1800,600,DATE '2026-12-05','En cours') RETURNING id INTO o1;
  INSERT INTO commandes(date_commande,client_id,modele,montant,acompte,date_livraison,statut)
    VALUES(DATE '2026-10-28',c2,'Tailleur satin bordeaux',950,300,DATE '2026-11-30','En attente') RETURNING id INTO o2;
  INSERT INTO commandes(date_commande,client_id,modele,montant,acompte,date_livraison,statut)
    VALUES(DATE '2026-11-03',c3,'Robe de mariee dentelle',3200,1000,DATE '2027-01-20','En cours') RETURNING id INTO o3;

  INSERT INTO production(id_commande,etape,id_employe,date_debut,date_fin_prevue,priorite,avancement)
    VALUES(o1,'Coupe',e2,DATE '2026-10-25',DATE '2026-11-05','Haute',100) RETURNING id INTO p1;
  INSERT INTO production(id_commande,etape,id_employe,date_debut,date_fin_prevue,priorite,avancement)
    VALUES(o1,'Couture',e1,DATE '2026-11-06',DATE '2026-11-28','Haute',40) RETURNING id INTO p2;
  INSERT INTO production(id_commande,etape,id_employe,date_debut,date_fin_prevue,priorite,avancement)
    VALUES(o2,'Coupe',e2,DATE '2026-11-10',DATE '2026-11-17','Moyenne',0) RETURNING id INTO p3;
  INSERT INTO production(id_commande,etape,id_employe,date_debut,date_fin_prevue,priorite,avancement)
    VALUES(o3,'Broderie',e3,DATE '2026-11-08',DATE '2026-12-20','Basse',15) RETURNING id INTO p4;

  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p1,(SELECT id FROM materials WHERE lot = 'SOI-2601'),4.5);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p1,(SELECT id FROM materials WHERE lot = 'DBL-2607'),4);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p2,(SELECT id FROM materials WHERE lot = 'FIL-2603'),3);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p2,(SELECT id FROM materials WHERE lot = 'ZIP-2606'),1);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p3,(SELECT id FROM materials WHERE lot = 'DBL-2607'),3);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p4,(SELECT id FROM materials WHERE lot = 'DEN-2602'),6);
  INSERT INTO necessite(id_production,id_matiere,quantite) VALUES(p4,(SELECT id FROM materials WHERE lot = 'BTN-2604'),20);
  COMMIT;
END;
/
