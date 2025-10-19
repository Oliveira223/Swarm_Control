# Makefile completo para enxame SFML + detecção de dedo (Python venv)

# ----------------------------
# Variáveis
# ----------------------------
CXX = g++
CXXFLAGS = -std=c++17 -Wall -O2
LDFLAGS = -lsfml-graphics -lsfml-window -lsfml-system -lsfml-network

SRC = swarm.cpp
BIN = swarm

VENV_DIR = venv
PYTHON = $(VENV_DIR)/bin/python
#PY_SCRIPT = vision.py
# PY_SCRIPT = hand.py
PY_SCRIPT = body.py
# ----------------------------
# Targets
# ----------------------------

all: setup $(BIN)

# Cria o venv e instala pygame, caso não exista
setup:
	@if [ ! -d "$(VENV_DIR)" ]; then \
		python3 -m venv $(VENV_DIR); \
		echo "Virtual environment criado."; \
	else \
		echo "Virtual environment já existe."; \
	fi
	@$(PYTHON) -m pip install --upgrade pip
	@$(PYTHON) -m pip install pygame

# Compila o C++ (SFML + UDP)
$(BIN): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(BIN) $(LDFLAGS)

# Executa tudo: Python em background, depois C++
run: all
	@echo "Rodando detecção de dedo em Python..."
	@$(PYTHON) $(PY_SCRIPT) & 
	@sleep 1
	@echo "Rodando enxame SFML..."
	@./$(BIN)

# Limpeza
clean:
	rm -f $(BIN)
	rm -rf $(VENV_DIR)
