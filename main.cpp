#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

struct Note {
    std::string matricule;
    std::string nom;
    std::string prenom;
    double note;
};

struct ResultatLecture {
    std::vector<Note> notes;
    std::vector<std::string> erreurs;
};

std::string proteger(std::string_view champ) {
    if (champ.find_first_of(";\"\n\r") == std::string_view::npos) {
        return std::string(champ);
    }
    std::string resultat = "\"";
    for (char c : champ) {
        if (c == '"') resultat += "\"\"";
        else resultat += c;
    }
    resultat += '"';
    return resultat;
}

std::string formaterNote(double note) {
    std::ostringstream flux;
    flux << std::fixed << std::setprecision(2) << note;
    std::string texte = flux.str();
    for (char& c : texte) if (c == '.') c = ',';
    return texte;
}

void ecrireCsv(const fs::path& chemin, const std::vector<Note>& notes) {
    fs::path temporaire = chemin;
    temporaire += ".tmp";

    {
        std::ofstream sortie(temporaire, std::ios::binary);
        if (!sortie) throw std::runtime_error("ouverture impossible : " + temporaire.string());

        sortie << "\xEF\xBB\xBF"; // BOM UTF-8 pour Excel
        sortie << "matricule;nom;prenom;note\r\n";
        for (const auto& n : notes) {
            sortie << proteger(n.matricule) << ';'
                   << proteger(n.nom) << ';'
                   << proteger(n.prenom) << ';'
                   << formaterNote(n.note) << "\r\n";
        }
        sortie.flush();
        if (!sortie) throw std::runtime_error("ecriture impossible : " + temporaire.string());
    }
    fs::rename(temporaire, chemin);
}

std::vector<std::string> decouper(std::string_view ligne) {
    std::vector<std::string> champs;
    std::string champ;
    bool dansGuillemets = false;

    for (std::size_t i = 0; i < ligne.size(); ++i) {
        char c = ligne[i];
        if (dansGuillemets) {
            if (c == '"' && i + 1 < ligne.size() && ligne[i + 1] == '"') {
                champ += '"';
                ++i;
            } else if (c == '"') {
                dansGuillemets = false;
            } else {
                champ += c;
            }
        } else if (c == '"') {
            dansGuillemets = true;
        } else if (c == ';') {
            champs.push_back(std::move(champ));
            champ.clear();
        } else {
            champ += c;
        }
    }
    champs.push_back(std::move(champ));
    return champs;
}

std::optional<double> analyserNote(std::string texte) {
    for (char& c : texte) if (c == ',') c = '.';
    try {
        std::size_t lus = 0;
        double note = std::stod(texte, &lus);
        if (lus != texte.size() || note < 0.0 || note > 20.0) return std::nullopt;
        return note;
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

ResultatLecture lireCsv(const fs::path& chemin) {
    std::ifstream entree(chemin, std::ios::binary);
    if (!entree) throw std::runtime_error("ouverture impossible : " + chemin.string());

    ResultatLecture resultat;
    std::string ligne;
    std::size_t numero = 0;

    while (std::getline(entree, ligne)) {
        ++numero;
        if (!ligne.empty() && ligne.back() == '\r') ligne.pop_back();

        if (numero == 1) {
            // Retirer le BOM
            if (ligne.rfind("\xEF\xBB\xBF", 0) == 0) ligne.erase(0, 3);
            if (ligne != "matricule;nom;prenom;note") {
                throw std::runtime_error("en-tete CSV invalide");
            }
            continue;
        }
        if (ligne.empty()) continue;

        auto champs = decouper(ligne);
        auto note = champs.size() == 4 ? analyserNote(champs[3]) : std::nullopt;
        if (champs.size() != 4 || champs[0].empty() || !note) {
            resultat.erreurs.push_back("ligne " + std::to_string(numero) + " : " + ligne);
            continue;
        }
        resultat.notes.push_back({champs[0], champs[1], champs[2], *note});
    }
    return resultat;
}

int main() {
    const fs::path chemin = "notes.csv";
    const std::vector<Note> notes{
        {"ETU-2026-001", "Amadou", "Aicha", 14.50},
        {"ETU-2026-002", "Moussa; dit \"le calme\"", "Ibrahim", 9.75},
        {"ETU-2026-003", "Fatima", "Zahra", 17.00}
    };

    ecrireCsv(chemin, notes);
    std::cout << "Fichier ecrit : " << chemin << "\n";

    // On ajoute a la main trois lignes invalides, en mode append
    {
        std::ofstream ajout(chemin, std::ios::binary | std::ios::app);
        ajout << "ETU-2026-004;Test;Note;25,00\r\n";
        ajout << "ligne sans separateur\r\n";
        ajout << ";Sans;Matricule;12,00\r\n";
    }

    auto resultat = lireCsv(chemin);
    std::cout << resultat.notes.size() << " note(s) valide(s) relue(s)\n";
    for (const auto& n : resultat.notes) {
        std::cout << n.matricule << " " << n.nom << " " << n.prenom
                  << " : " << formaterNote(n.note) << "\n";
    }
    std::cout << resultat.erreurs.size() << " ligne(s) invalide(s)\n";
    for (const auto& erreur : resultat.erreurs) {
        std::cout << "  " << erreur << "\n";
    }
}