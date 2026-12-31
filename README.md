# HACKNOVA — Module Employés (`module_employés`)

Application desktop C++/Qt du module **Employés & Authentification** de la plateforme **HACKNOVA** (gestion de hackathon intelligent).

Ce dépôt prépare le module autonome de gestion des employés, avec écran de connexion, assistant « Mot de passe oublié ? », tableau de bord statistique, exports CSV/PDF et mode démo hors ligne SQLite intégré.

---

## Fonctionnalités principales

- **Authentification** : connexion par compte employé ou compte administrateur (`UTILISATEURS`), gestion des rôles (`Administrateur`, `Responsable RH`) et des statuts (`Actif`, `Inactif`).
- **Gestion des employés (CRUD)** : ajout, consultation, modification, suppression, recherche, tri et affectation à une salle.
- **Statistiques en direct** : indicateurs synthétiques et graphiques de répartition par rôle et statut.
- **Exports** : export de données au format CSV et PDF.
- **Mot de passe oublié** : assistant en plusieurs étapes avec code de vérification à 6 chiffres (envoi SMTP Gmail SSL configurable, ou affichage en mode démo si aucun compte Gmail n'est configuré).
- **Assistant IA optionnel** : chatbot local en lecture seule via [Ollama](https://ollama.com/) (`qwen2.5:3b` par défaut).
- **Base de données hybride** :
  - **Oracle via QODBC** lorsque les variables d'environnement de connexion sont configurées et accessibles.
  - **Mode démo hors ligne SQLite** intégré automatiquement lorsqu'Oracle n'est pas configuré ou indisponible, avec schéma et données fictives (`Resources/demo/`).

> Dans ce module autonome, les autres modules affichés dans le menu latéral sont présents à titre d'interface et signalent qu'ils ne sont pas disponibles dans cette branche.

---

## Architecture du projet

```text
.
├── HACKNOVA_Lina_Employes.pro   # Fichier projet Qt (qmake)
├── main.cpp                     # Point d'entrée Qt et initialisation
├── mainwindow.h / .cpp          # Fenêtre principale, connexion et navigation latérale
├── connection.h / .cpp          # Connexion Oracle (QODBC) + bascule SQLite hors ligne
├── hnlite.h / .cpp              # Pilote SQLite intégré avec compatibilité dialecte Oracle
├── employe.h / .cpp / .ui       # Logique métier et interface du module Employés
├── recuperation.h / .cpp        # Assistant « Mot de passe oublié ? » et config Gmail locale
├── settings.h / .cpp            # Page Profil et Paramètres
├── statistiques.h / .cpp        # Graphiques et statistiques en direct
├── apparence.h / .cpp           # Thèmes (sombre/clair), palette et icônes vectorielles
├── harmonisation.h / .cpp       # Harmonisation visuelle des composants Qt
├── hnui.h / .cpp                # Composants d'interface communs (modales, alertes, spinner)
├── son.h / .cpp                 # Retours sonores de l'interface
├── Resources/
│   ├── resources.qrc            # Manifeste de ressources Qt
│   ├── logo.png                 # Logo affiché dans l'application
│   └── demo/
│       ├── hn_schema.sql        # Schéma SQL du mode démo (sans données personnelles)
│       └── hn_donnees.sql       # Données fictives de démonstration
└── third_party/
    └── sqlite/
        ├── sqlite3.h            # En-tête SQLite (domaine public)
        └── libsqlite3.a         # Bibliothèque statique SQLite pour MinGW 64-bit
```

---

## Prérequis

- **Qt** : `6.7.3` (MinGW 64-bit) avec les modules :
  - `core`, `gui`, `widgets`, `sql`, `printsupport`, `serialport`, `network`, `multimedia`, `multimediawidgets`
- **Compilateur** : MinGW 64-bit (ex. `mingw1120_64` fourni avec Qt)
- **Système testé** : Windows 10/11
- **Optionnel** :
  - Oracle XE + pilote ODBC système configuré (pour le mode connecté)
  - Ollama en local (pour l'assistant IA)
  - Compte Gmail avec mot de passe d'application (pour l'envoi réel des codes de réinitialisation)

---

## Compilation et lancement

### Avec Qt Creator

1. Ouvrez le fichier `HACKNOVA_Lina_Employes.pro` dans Qt Creator.
2. Sélectionnez le kit **Desktop Qt 6.7.3 MinGW 64-bit**.
3. Compilez puis exécutez le projet (`Ctrl+R`).

### En ligne de commande (Windows PowerShell)

```powershell
$env:Path = "C:\Qt\6.7.3\mingw_64\bin;C:\Qt\Tools\mingw1120_64\bin;" + $env:Path

mkdir build_local
cd build_local

qmake ..\HACKNOVA_Lina_Employes.pro
mingw32-make -j4
```

L'exécutable généré se trouve dans `build_local\release\HACKNOVA_Lina_Employes.exe` (ou `build_local\debug\` selon la configuration).

---

## Configuration (exemples fictifs)

Aucun identifiant réel n'est stocké dans le code source. Toutes les configurations sensibles passent par des **variables d'environnement** (ou un fichier local ignoré par Git).

### 1. Mode démo hors ligne (par défaut)

Si aucune variable Oracle n'est définie, l'application démarre automatiquement sur une base SQLite locale initialisée avec des données fictives.

- **Compte administrateur de démo (fictif)** : `admin` / `admin`
- **Employés fictifs** : `EMP-001` à `EMP-010` avec mot de passe de démonstration `DemoPass2026` et adresses e-mail fictives (`@hacknova.tn` / `@hacknova.example`).

Pour forcer explicitement le mode démo :

```powershell
$env:HACKNOVA_MODE = "demo"
```

### 2. Mode Oracle (optionnel)

Définissez vos propres paramètres ODBC dans votre environnement (ne jamais les commiter) :

```powershell
$env:HACKNOVA_MODE     = "oracle"
$env:HACKNOVA_DSN      = "MON_DSN_ORACLE"
$env:HACKNOVA_USER     = "mon_utilisateur_exemple"
$env:HACKNOVA_PASSWORD = "mon_mot_de_passe_exemple"
```

Dans Qt Creator : **Projets → Exécution → Environnement**.

### 3. Envoi d'e-mails Gmail SMTP (optionnel)

Pour activer l'envoi réel des codes « Mot de passe oublié ? », utilisez soit les variables d'environnement :

```powershell
$env:HACKNOVA_GMAIL_ADDRESS      = "expediteur.exemple@gmail.com"
$env:HACKNOVA_GMAIL_APP_PASSWORD = "abcd efgh ijkl mnop"
```

soit un fichier local `hacknova_mail.ini` (non versionné, listé dans `.gitignore`) :

```ini
[gmail]
address=expediteur.exemple@gmail.com
app_password=abcdefghijklmnop
```

> Utilisez exclusivement un mot de passe d'application Google de 16 caractères, jamais le mot de passe principal d'un compte. Sans configuration, l'application fonctionne toujours en mode démo.

### 4. Chatbot Ollama local (optionnel)

```powershell
ollama serve
ollama pull qwen2.5:3b
```

Variables optionnelles pour personnaliser l'adresse ou le modèle :

```powershell
$env:HACKNOVA_OLLAMA_URL   = "http://localhost:11434"
$env:HACKNOVA_OLLAMA_MODEL = "qwen2.5:3b"
```

---

## Sécurité et données exclues du dépôt

- Aucun mot de passe Oracle ni clé SMTP n'est inclus dans le code source.
- Les exports SQL réels, sauvegardes de base de données, fichiers générés (`build/`, `Executable/`), préférences locales (`.qtcreator/`, `*.pro.user`) et photos personnelles d'équipe sont exclus.
- Les mots de passe présents dans `Resources/demo/hn_donnees.sql` sont strictement fictifs et réservés au mode de démonstration local.

---

## Guide rapide de publication sur la branche `module_employés`

> Ce dossier est préparé **sans push automatique**. Après vérification finale de votre part :

```powershell
git clone https://github.com/richelife05/projetC-hacknova.git
cd projetC-hacknova
git checkout -b module_employés

# Copier le contenu de ce dossier préparé dans le dépôt cloné, puis :
git status
git add .
git commit -m "Ajout du module Employes (Qt 6.7.3)"
git push -u origin module_employés
```
