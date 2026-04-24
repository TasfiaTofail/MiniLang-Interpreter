#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <map>
#include <memory>
#include <stdexcept>
#include <algorithm>

using namespace std;

enum TokenType {
    NUMBER, STRING, IDENTIFIER,
    PLUS, MINUS, MUL, DIV, ASSIGN, EQ, LT, GT,
    LPAREN, RPAREN, LBRACE, RBRACE, LBRACKET, RBRACKET,
    COMMA, SEMICOLON,
    LET, FN, RETURN, IF, ELSE, WHILE,
    END_OF_FILE
};

struct Token {
    TokenType type;
    string value;
};

enum ValueType { V_INT, V_STR, V_ARR, V_NULL };

struct Value {
    ValueType type;
    int int_val = 0;
    string str_val = "";
    vector<shared_ptr<Value>> arr_val;

    Value(int v) : type(V_INT), int_val(v) {}
    Value(string v) : type(V_STR), str_val(v) {}
    Value(vector<shared_ptr<Value>> v) : type(V_ARR), arr_val(v) {}
    Value() : type(V_NULL) {}

    string to_string() const {
        if (type == V_INT) return std::to_string(int_val);
        if (type == V_STR) return str_val;
        if (type == V_ARR) {
            string s = "[";
            for(size_t i=0; i<arr_val.size(); ++i) {
                s += arr_val[i]->to_string() + (i == arr_val.size()-1 ? "" : ", ");
            }
            return s + "]";
        }
        return "null";
    }
};

class Lexer {
    string text;
    size_t pos = 0;
public:
    Lexer(string input) : text(input) {}
    char cur() { return pos < text.size() ? text[pos] : '\0'; }
    void adv() { pos++; }
    vector<Token> tokenize() {
        vector<Token> tokens;
        while (cur() != '\0') {
            if (isspace(cur())) { adv(); continue; }
            if (isdigit(cur())) {
                string s; while(isdigit(cur())) { s += cur(); adv(); }
                tokens.push_back({NUMBER, s}); continue;
            }
            if (cur() == '"') {
                adv(); string s; while(cur() != '"' && cur() != '\0') { s += cur(); adv(); }
                adv(); tokens.push_back({STRING, s}); continue;
            }
            if (isalpha(cur())) {
                string s; while(isalnum(cur()) || cur() == '_') { s += cur(); adv(); }
                if (s == "let") tokens.push_back({LET, s});
                else if (s == "fn") tokens.push_back({FN, s});
                else if (s == "return") tokens.push_back({RETURN, s});
                else if (s == "if") tokens.push_back({IF, s});
                else if (s == "else") tokens.push_back({ELSE, s});
                else if (s == "while") tokens.push_back({WHILE, s});
                else tokens.push_back({IDENTIFIER, s});
                continue;
            }
            if (cur() == '=' && text[pos+1] == '=') { tokens.push_back({EQ, "=="}); adv(); adv(); }
            else if (cur() == '=') { tokens.push_back({ASSIGN, "="}); adv(); }
            else if (cur() == '<') { tokens.push_back({LT, "<"}); adv(); }
            else if (cur() == '>') { tokens.push_back({GT, ">"}); adv(); }
            else if (cur() == '+') { tokens.push_back({PLUS, "+"}); adv(); }
            else if (cur() == '-') { tokens.push_back({MINUS, "-"}); adv(); }
            else if (cur() == '*') { tokens.push_back({MUL, "*"}); adv(); }
            else if (cur() == '/') { tokens.push_back({DIV, "/"}); adv(); }
            else if (cur() == '(') { tokens.push_back({LPAREN, "("}); adv(); }
            else if (cur() == ')') { tokens.push_back({RPAREN, ")"}); adv(); }
            else if (cur() == '{') { tokens.push_back({LBRACE, "{"}); adv(); }
            else if (cur() == '}') { tokens.push_back({RBRACE, "}"}); adv(); }
            else if (cur() == '[') { tokens.push_back({LBRACKET, "["}); adv(); }
            else if (cur() == ']') { tokens.push_back({RBRACKET, "]"}); adv(); }
            else if (cur() == ',') { tokens.push_back({COMMA, ","}); adv(); }
            else if (cur() == ';') { tokens.push_back({SEMICOLON, ";"}); adv(); }
            else adv();
        }
        tokens.push_back({END_OF_FILE, ""});
        return tokens;
    }
};

struct Node { virtual ~Node() {} };
struct NumNode : Node { int val; NumNode(int v) : val(v) {} };
struct StrNode : Node { string val; StrNode(string v) : val(v) {} };
struct VarNode : Node { string name; VarNode(string n) : name(n) {} };
struct AssignNode : Node { string name; shared_ptr<Node> val; AssignNode(string n, shared_ptr<Node> v) : name(n), val(v) {} };
struct ArrNode : Node { vector<shared_ptr<Node>> items; ArrNode(vector<shared_ptr<Node>> i) : items(i) {} };
struct IndexNode : Node { shared_ptr<Node> arr; shared_ptr<Node> idx; IndexNode(shared_ptr<Node> a, shared_ptr<Node> i) : arr(a), idx(i) {} };
struct BinNode : Node { shared_ptr<Node> left; Token op; shared_ptr<Node> right; BinNode(shared_ptr<Node> l, Token o, shared_ptr<Node> r) : left(l), op(o), right(r) {} };
struct IfNode : Node { shared_ptr<Node> cond, then_b, else_b; IfNode(shared_ptr<Node> c, shared_ptr<Node> t, shared_ptr<Node> e) : cond(c), then_b(t), else_b(e) {} };
struct WhileNode : Node { shared_ptr<Node> cond, body; WhileNode(shared_ptr<Node> c, shared_ptr<Node> b) : cond(c), body(b) {} };
struct CallNode : Node { string name; vector<shared_ptr<Node>> args; CallNode(string n, vector<shared_ptr<Node>> a) : name(n), args(a) {} };
struct RetNode : Node { shared_ptr<Node> val; RetNode(shared_ptr<Node> v) : val(v) {} };
struct Block : Node { vector<shared_ptr<Node>> stmts; bool is_scoped; Block(vector<shared_ptr<Node>> s, bool sc = true) : stmts(s), is_scoped(sc) {} };
struct FnNode : Node { string name; vector<string> params; shared_ptr<Node> body; FnNode(string n, vector<string> p, shared_ptr<Node> b) : name(n), params(p), body(b) {} };

class Parser {
    vector<Token> tokens; size_t pos = 0;
public:
    Parser(vector<Token> t) : tokens(t) {}
    Token cur() { return tokens[pos]; }
    void adv() { if (pos < tokens.size()) pos++; }
    void exp(TokenType t) { if (cur().type != t) throw runtime_error("Expected token " + to_string(t)); adv(); }

    shared_ptr<Node> factor() {
        Token t = cur();
        if (t.type == NUMBER) { adv(); return make_shared<NumNode>(stoi(t.value)); }
        if (t.type == STRING) { adv(); return make_shared<StrNode>(t.value); }
        if (t.type == LBRACKET) {
            adv(); vector<shared_ptr<Node>> items;
            if (cur().type != RBRACKET) {
                items.push_back(expr());
                while(cur().type == COMMA) { adv(); items.push_back(expr()); }
            }
            exp(RBRACKET); return make_shared<ArrNode>(items);
        }
        if (t.type == IDENTIFIER) {
            string name = t.value; adv();
            if (cur().type == LPAREN) {
                adv(); vector<shared_ptr<Node>> args;
                if (cur().type != RPAREN) {
                    args.push_back(expr());
                    while(cur().type == COMMA) { adv(); args.push_back(expr()); }
                }
                exp(RPAREN); return make_shared<CallNode>(name, args);
            }
            shared_ptr<Node> var = make_shared<VarNode>(name);
            while (cur().type == LBRACKET) {
                adv(); shared_ptr<Node> idx = expr(); exp(RBRACKET);
                var = make_shared<IndexNode>(var, idx);
            }
            return var;
        }
        if (t.type == LPAREN) { adv(); auto n = expr(); exp(RPAREN); return n; }
        throw runtime_error("Unexpected token: " + t.value);
    }

    shared_ptr<Node> term() {
        auto n = factor();
        while (cur().type == MUL || cur().type == DIV) { Token o = cur(); adv(); n = make_shared<BinNode>(n, o, factor()); }
        return n;
    }

    shared_ptr<Node> expr() {
        auto n = term();
        while (cur().type == PLUS || cur().type == MINUS || cur().type == EQ || cur().type == LT || cur().type == GT) {
            Token o = cur(); adv(); n = make_shared<BinNode>(n, o, term());
        }
        return n;
    }

    shared_ptr<Node> statement() {
        if (cur().type == LET) {
            adv(); string n = cur().value; exp(IDENTIFIER); exp(ASSIGN);
            auto v = expr(); if(cur().type == SEMICOLON) adv(); return make_shared<AssignNode>(n, v);
        }
        if (cur().type == IDENTIFIER && tokens[pos+1].type == ASSIGN) {
            string n = cur().value; adv(); adv(); auto v = expr(); 
            if(cur().type == SEMICOLON) adv(); return make_shared<AssignNode>(n, v);
        }
        if (cur().type == IF) {
            adv(); exp(LPAREN); auto c = expr(); exp(RPAREN); auto t = statement();
            shared_ptr<Node> e = nullptr; if(cur().type == ELSE) { adv(); e = statement(); }
            return make_shared<IfNode>(c, t, e);
        }
        if (cur().type == WHILE) {
            adv(); exp(LPAREN); auto c = expr(); exp(RPAREN); return make_shared<WhileNode>(c, statement());
        }
        if (cur().type == FN) {
            adv(); string n = cur().value; exp(IDENTIFIER); exp(LPAREN);
            vector<string> p; if(cur().type != RPAREN) {
                p.push_back(cur().value); exp(IDENTIFIER);
                while(cur().type == COMMA) { adv(); p.push_back(cur().value); exp(IDENTIFIER); }
            }
            exp(RPAREN); return make_shared<FnNode>(n, p, statement());
        }
        if (cur().type == RETURN) { adv(); auto v = expr(); if(cur().type == SEMICOLON) adv(); return make_shared<RetNode>(v); }
        if (cur().type == LBRACE) {
            adv(); vector<shared_ptr<Node>> s;
            while(cur().type != RBRACE && cur().type != END_OF_FILE) s.push_back(statement());
            exp(RBRACE); return make_shared<Block>(s, true);
        }
        auto e = expr(); if(cur().type == SEMICOLON) adv(); return e;
    }

    shared_ptr<Node> parse() {
        vector<shared_ptr<Node>> s;
        while (cur().type != END_OF_FILE) s.push_back(statement());
        return make_shared<Block>(s, false);
    }
};

struct Env {
    map<string, shared_ptr<Value>> vars;
    shared_ptr<Env> parent;
    Env(shared_ptr<Env> p = nullptr) : parent(p) {}
    void set(string name, shared_ptr<Value> val) { vars[name] = val; }
    shared_ptr<Value> get(string name) {
        if (vars.count(name)) return vars[name];
        if (parent) return parent->get(name);
        throw runtime_error("Undefined variable: " + name);
    }
};

struct RetSig { shared_ptr<Value> val; };

class Interpreter {
    shared_ptr<Env> globals = make_shared<Env>();
    map<string, shared_ptr<FnNode>> funcs;
public:
    shared_ptr<Value> visit(shared_ptr<Node> node, shared_ptr<Env> env) {
        if (!node) return make_shared<Value>();
        if (auto n = dynamic_cast<NumNode*>(node.get())) return make_shared<Value>(n->val);
        if (auto n = dynamic_cast<StrNode*>(node.get())) return make_shared<Value>(n->val);
        if (auto n = dynamic_cast<ArrNode*>(node.get())) {
            vector<shared_ptr<Value>> vals;
            for(auto& i : n->items) vals.push_back(visit(i, env));
            return make_shared<Value>(vals);
        }
        if (auto n = dynamic_cast<VarNode*>(node.get())) return env->get(n->name);
        if (auto n = dynamic_cast<AssignNode*>(node.get())) {
            auto v = visit(n->val, env); env->set(n->name, v); return v;
        }
        if (auto n = dynamic_cast<IndexNode*>(node.get())) {
            auto a = visit(n->arr, env); auto i = visit(n->idx, env);
            return a->arr_val.at(i->int_val);
        }
        if (auto n = dynamic_cast<BinNode*>(node.get())) {
            auto l = visit(n->left, env), r = visit(n->right, env);
            if (n->op.type == PLUS) {
                if (l->type == V_STR || r->type == V_STR) return make_shared<Value>(l->to_string() + r->to_string());
                return make_shared<Value>(l->int_val + r->int_val);
            }
            if (n->op.type == MINUS) return make_shared<Value>(l->int_val - r->int_val);
            if (n->op.type == MUL) return make_shared<Value>(l->int_val * r->int_val);
            if (n->op.type == DIV) return make_shared<Value>(l->int_val / r->int_val);
            if (n->op.type == EQ) return make_shared<Value>(l->int_val == r->int_val);
            if (n->op.type == LT) return make_shared<Value>(l->int_val < r->int_val);
            if (n->op.type == GT) return make_shared<Value>(l->int_val > r->int_val);
        }
        if (auto n = dynamic_cast<IfNode*>(node.get())) {
            if (visit(n->cond, env)->int_val) return visit(n->then_b, env);
            else if (n->else_b) return visit(n->else_b, env);
            return make_shared<Value>();
        }
        if (auto n = dynamic_cast<WhileNode*>(node.get())) {
            shared_ptr<Value> last; while(visit(n->cond, env)->int_val) last = visit(n->body, env);
            return last;
        }
        if (auto n = dynamic_cast<Block*>(node.get())) {
            shared_ptr<Env> active_env = n->is_scoped ? make_shared<Env>(env) : env;
            shared_ptr<Value> last;
            for(auto& s : n->stmts) last = visit(s, active_env);
            return last;
        }
        if (auto n = dynamic_cast<RetNode*>(node.get())) throw RetSig{ visit(n->val, env) };
        if (auto n = dynamic_cast<FnNode*>(node.get())) { funcs[n->name] = static_pointer_cast<FnNode>(node); return make_shared<Value>(); }
        if (auto n = dynamic_cast<CallNode*>(node.get())) {
            if (n->name == "print") {
                auto v = visit(n->args[0], env); cout << v->to_string() << endl; return v;
            }
            auto fn = funcs[n->name]; auto local = make_shared<Env>(globals);
            for(size_t i=0; i<fn->params.size(); ++i) local->set(fn->params[i], visit(n->args[i], env));
            try { visit(fn->body, local); } catch(RetSig& s) { return s.val; }
            return make_shared<Value>();
        }
        return make_shared<Value>();
    }
    void run(string code) {
        Lexer l(code); Parser p(l.tokenize()); visit(p.parse(), globals);
    }
};

int main(int argc, char* argv[]) {
    Interpreter interp;
    if (argc > 1) {
        ifstream file(argv[1]); string content((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
        interp.run(content);
    } else {
        cout << "MiniLang REPL (v2.1) - Type 'exit' to quit" << endl;
        string line; while (cout << ">>> " && getline(cin, line) && line != "exit") {
            if (line.empty()) continue;
            try { interp.run(line); } catch (exception& e) { cout << "Error: " << e.what() << endl; }
        }
    }
    return 0;
}