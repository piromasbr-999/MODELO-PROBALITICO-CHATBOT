#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <random>

using namespace std;

unordered_map<string, int> word_to_id;
vector<string> id_to_word;
unordered_map<long long, unordered_map<int, int>> model;

int get_word_id(const string& word) {
    auto it = word_to_id.find(word);
    if (it != word_to_id.end())
        return it->second;

    int id = word_to_id.size();
    word_to_id[word] = id;
    id_to_word.push_back(word);
    return id;
}

long long make_key(int w1, int w2) {
    return ((long long)w1 << 32) | w2;
}

vector<string> tokenize(const string& text) {
    vector<string> tokens;
    string word;

    for (unsigned char c : text) {
        if (isalpha(c))
            word += tolower(c);
        else {
            if (!word.empty()) {
                tokens.push_back(word);
                word.clear();
            }
        }
    }

    if (!word.empty())
        tokens.push_back(word);

    return tokens;
}

void train(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cout << "Erro ao abrir XML!\n";
        return;
    }

    cout << "Treinando...\n";

    string line;
    bool inside_text = false;

    while (getline(file, line)) {

        size_t start = line.find("<text");
        size_t end = line.find("</text>");

        if (start != string::npos) {
            inside_text = true;
            size_t close = line.find(">", start);
            if (close != string::npos)
                line = line.substr(close + 1);
        }

        if (inside_text) {

            if (end != string::npos) {
                line = line.substr(0, end);
                inside_text = false;
            }

            vector<string> words = tokenize(line);

            for (size_t i = 0; i + 2 < words.size(); i++) {
                int w1 = get_word_id(words[i]);
                int w2 = get_word_id(words[i + 1]);
                int w3 = get_word_id(words[i + 2]);

                model[make_key(w1, w2)][w3]++;
            }
        }
    }

    cout << "Treinamento finalizado.\n";
    cout << "Vocabulário: " << word_to_id.size() << endl;
    cout << "Trigramas: " << model.size() << endl;
}

void save_model(const string& filename) {
    ofstream out(filename, ios::binary);

    size_t vocab_size = id_to_word.size();
    out.write((char*)&vocab_size, sizeof(vocab_size));

    for (const string& word : id_to_word) {
        size_t len = word.size();
        out.write((char*)&len, sizeof(len));
        out.write(word.data(), len);
    }

    size_t model_size = model.size();
    out.write((char*)&model_size, sizeof(model_size));

    for (auto& pair : model) {
        out.write((char*)&pair.first, sizeof(pair.first));

        size_t inner_size = pair.second.size();
        out.write((char*)&inner_size, sizeof(inner_size));

        for (auto& inner : pair.second) {
            out.write((char*)&inner.first, sizeof(inner.first));
            out.write((char*)&inner.second, sizeof(inner.second));
        }
    }

    cout << "Modelo salvo em " << filename << endl;
}

bool load_model(const string& filename) {
    ifstream in(filename, ios::binary);
    if (!in.is_open())
        return false;

    size_t vocab_size;
    in.read((char*)&vocab_size, sizeof(vocab_size));

    id_to_word.resize(vocab_size);

    for (size_t i = 0; i < vocab_size; i++) {
        size_t len;
        in.read((char*)&len, sizeof(len));

        string word(len, ' ');
        in.read(&word[0], len);

        id_to_word[i] = word;
        word_to_id[word] = i;
    }

    size_t model_size;
    in.read((char*)&model_size, sizeof(model_size));

    for (size_t i = 0; i < model_size; i++) {
        long long key;
        in.read((char*)&key, sizeof(key));

        size_t inner_size;
        in.read((char*)&inner_size, sizeof(inner_size));

        for (size_t j = 0; j < inner_size; j++) {
            int next, count;
            in.read((char*)&next, sizeof(next));
            in.read((char*)&count, sizeof(count));
            model[key][next] = count;
        }
    }

    cout << "Modelo carregado do binário.\n";
    cout << "Vocabulário: " << word_to_id.size() << endl;
    cout << "Trigramas: " << model.size() << endl;

    return true;
}

int sample_next(long long key) {
    if (!model.count(key))
        return -1;

    int total = 0;
    for (auto& p : model[key])
        total += p.second;

    static random_device rd;
    static mt19937 gen(rd());
    uniform_int_distribution<> dis(1, total);

    int r = dis(gen);
    int sum = 0;

    for (auto& p : model[key]) {
        sum += p.second;
        if (r <= sum)
            return p.first;
    }

    return -1;
}

void generate(const string& input) {
    vector<string> words = tokenize(input);
    if (words.size() < 2) {
        cout << "Digite pelo menos duas palavras.\n";
        return;
    }

    if (!word_to_id.count(words[words.size()-2]) ||
        !word_to_id.count(words[words.size()-1])) {
        cout << "Palavras desconhecidas.\n";
        return;
    }

    int w1 = word_to_id[words[words.size()-2]];
    int w2 = word_to_id[words[words.size()-1]];

    cout << input;

    for (int i = 0; i < 20; i++) {
        int next = sample_next(make_key(w1, w2));
        if (next == -1)
            break;

        cout << " " << id_to_word[next];
        w1 = w2;
        w2 = next;
    }

    cout << endl;
}

int main(int argc, char* argv[]) {

    if (load_model("modelo.bin")) {
        // carregou
    } else {
        if (argc < 2) {
            cout << "Uso: ./main CAMINHO_XML\n";
            return 1;
        }

        train(argv[1]);
        save_model("modelo.bin");
    }

    while (true) {
        cout << "\nDigite início da frase: ";
        string input;
        getline(cin, input);
        generate(input);
    }
}
