#include <WiFi.h>
#include <WebServer.h>
#include <cmath>

// Definição dos pinos dos LEDs (Apenas os 4 bits menos significativos serão exibidos fisicamente)
const int pinosLeds[] = {2, 3, 4, 5};

WebServer server(80);

// String contendo o HTML/JS atualizado para 16 bits, Divisão e Teste de Desempenho
const char HTML_PAGINA[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Calculadora 16-Bits ESP32-C3</title>
    <style>
        body { font-family: Arial, sans-serif; background-color: #f0f2f5; text-align: center; padding: 20px; }
        .container { background: white; padding: 20px; border-radius: 10px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); display: inline-block; position: relative; max-width: 90%; }
        input, select, button { padding: 10px; margin: 10px; font-size: 16px; border-radius: 5px; border: 1px solid #ccc; text-align: center; }
        input { width: 220px; letter-spacing: 2px; font-weight: bold; font-family: monospace; }
        button { background-color: #007bff; color: white; cursor: pointer; border: none; }
        button:hover { background-color: #0056b3; }
        #resposta { margin-top: 20px; font-weight: bold; color: #333; text-align: left; background: #e9ecef; padding: 15px; border-radius: 5px; font-family: monospace; }
        .perf-container { margin: 15px 0; padding: 10px; background: #fff3cd; border-radius: 5px; border: 1px solid #ffeeba; }
        
        /* Estilos dos Pop-ups de Erro */
        .popup-overflow {
            background-color: #ff4c4c;
            color: white;
            padding: 15px;
            border-radius: 8px;
            font-size: 18px;
            font-weight: bold;
            margin-top: 15px;
            box-shadow: 0 4px 8px rgba(255, 0, 0, 0.4);
            animation: piscar 1s infinite;
            text-align: center;
        }
        .popup-zero {
            background-color: #ff9800;
            color: white;
            padding: 15px;
            border-radius: 8px;
            font-size: 18px;
            font-weight: bold;
            margin-top: 15px;
            box-shadow: 0 4px 8px rgba(255, 152, 0, 0.4);
            animation: piscar 1s infinite;
            text-align: center;
        }
        @keyframes piscar {
            0% { opacity: 1; }
            50% { opacity: 0.7; }
            100% { opacity: 1; }
        }
        .hidden { display: none !important; }
    </style>
</head>
<body>

<div class="container">
    <h2>Calculadora Binária de 16 Bits</h2>
    <p>Insira os valores em binário com 16 bits (ex: 0000000000000110)</p>
    
    <form id="calcForm">
        <input type="text" id="opA" maxlength="16" placeholder="0000000000000000" pattern="[01]{16}" required>
        
        <select id="operacao">
            <option value="add">Soma (+)</option>
            <option value="sub">Subtração (-)</option>
            <option value="mul">Multiplicação (*)</option>
            <option value="div">Divisão (/)</option>
            <option value="fat">Fatorial (!)</option>
        </select>
        
        <input type="text" id="opB" maxlength="16" placeholder="0000000000000000" pattern="[01]{16}" required>
        
        <div class="perf-container">
            <input type="checkbox" id="perfCheck" disabled>
            <label for="perfCheck"><b>Verificar Desempenho (Executar 5x)</b><br><small>Disponível apenas para *, / e !</small></label>
        </div>
        
        <button type="submit">Enviar para o ESP32</button>
    </form>

    <div id="resposta">Aguardando comando...</div>
</div>

<script>
    const operacaoSelect = document.getElementById('operacao');
    const opBInput = document.getElementById('opB');
    const perfCheck = document.getElementById('perfCheck');

    // Monitora modificações na operação para ajustar campos unários e checkbox de benchmark
    operacaoSelect.addEventListener('change', function() {
        if (this.value === 'fat') {
            opBInput.classList.add('hidden');
            opBInput.required = false;
            opBInput.value = '0000000000000000';
        } else {
            opBInput.classList.remove('hidden');
            opBInput.required = true;
            if (opBInput.value === '0000000000000000') opBInput.value = '';
        }

        // Habilita teste de performance apenas para multiplicação, divisão e fatorial
        if (this.value === 'mul' || this.value === 'div' || this.value === 'fat') {
            perfCheck.disabled = false;
        } else {
            perfCheck.disabled = true;
            perfCheck.checked = false;
        }
    });

    document.getElementById('calcForm').addEventListener('submit', function(e) {
        e.preventDefault();

        const a = document.getElementById('opA').value;
        const b = document.getElementById('opB').value;
        const op = document.getElementById('operacao').value;
        const perf = perfCheck.checked ? "true" : "false";
        
        const respostaDiv = document.getElementById('resposta');
        respostaDiv.innerText = "Processando no hardware...";

        const url = `/calc?a=${a}&b=${b}&op=${op}&perf=${perf}`;
        
        fetch(url)
            .then(response => response.text())
            .then(data => {
                respostaDiv.innerHTML = data;
            })
            .catch(error => {
                respostaDiv.innerText = "Erro ao se comunicar com o ESP32.";
                console.error('Erro:', error);
            });
    });
</script>

</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", HTML_PAGINA);
}

void handleCalc() {
  if (!server.hasArg("a") || !server.hasArg("b") || !server.hasArg("op")) {
    server.send(400, "text/plain", "Parâmetros ausentes.");
    return;
  }

  String strA = server.arg("a");
  String strB = server.arg("b");
  String op   = server.arg("op");
  bool isPerf = (server.hasArg("perf") && server.arg("perf") == "true");

  // Conversão de binário bruto para inteiros de 32 bits internos
  int valA = strtol(strA.c_str(), NULL, 2);
  int valB = strtol(strB.c_str(), NULL, 2);
  
  // Interpretação de Complemento de Dois para 16 bits (-32768 a 32767)
  int sA = (valA & 0x8000) ? (valA - 65536) : valA;
  int sB = (valB & 0x8000) ? (valB - 65536) : valB;

  int resultado = 0;
  bool overflow = false;
  bool divByZero = false;

  // Variáveis para armazenamento das métricas de tempo
  unsigned long tempos[5] = {0};
  double media = 0.0;
  double desvioPadrao = 0.0;

  if (isPerf && (op == "mul" || op == "div" || op == "fat")) {
    // Bloco de teste de performance (Executa a operação 5 vezes monitorando o tempo)
    for (int i = 0; i < 5; i++) {
      volatile int vA = sA;
      volatile int vB = sB;
      volatile int vRes = 0;
      
      unsigned long start = micros();
      
      if (op == "mul") {
        long long calcMul = (long long)vA * (long long)vB;
        if (calcMul < -32768 || calcMul > 32767) overflow = true;
        vRes = (int)calcMul;
      } 
      else if (op == "div") {
        if (vB == 0) {
          divByZero = true;
          vRes = 0; // Prevenção de quebra do microcontrolador
        } else if (vA == -32768 && vB == -1) {
          overflow = true; // -32768 / -1 = +32768 (Fora do limite de 16 bits sinalizado)
          vRes = 0;
        } else {
          vRes = vA / vB;
        }
      }
      else if (op == "fat") {
        if (vA < 0 || vA > 7) {
          overflow = true;
          vRes = 0;
        } else {
          int calcFat = 1;
          for (int j = 1; j <= vA; j++) {
            calcFat *= j;
          }
          vRes = calcFat;
        }
      }
      
      unsigned long end = micros();
      tempos[i] = end - start;
      resultado = vRes; 
    }

    unsigned long somaTempos = 0;
    for (int i = 0; i < 5; i++) {
      somaTempos += tempos[i];
    }
    media = (double)somaTempos / 5.0;

    double somaVariancia = 0.0;
    for (int i = 0; i < 5; i++) {
      somaVariancia += pow((double)tempos[i] - media, 2);
    }
    desvioPadrao = sqrt(somaVariancia / 5.0);

  } else {
    // Execução única normal
    if (op == "add") {
      resultado = sA + sB;
    } else if (op == "sub") {
      resultado = sA - sB;
    } else if (op == "mul") {
      long long calcMul = (long long)sA * (long long)sB;
      if (calcMul < -32768 || calcMul > 32767) overflow = true;
      resultado = (int)calcMul;
    } else if (op == "div") {
      if (sB == 0) {
        divByZero = true;
        resultado = 0;
      } else if (sA == -32768 && sB == -1) {
        overflow = true;
        resultado = 0;
      } else {
        resultado = sA / sB;
      }
    } else if (op == "fat") {
      if (sA < 0 || sA > 7) {
        overflow = true;
        resultado = 0;
      } else {
        int calcFat = 1;
        for (int i = 1; i <= sA; i++) {
          calcFat *= i;
        }
        resultado = calcFat;
      }
    }
  }

  // Aplica o mascaramento final de 16 bits limpos
  int resultado16Bits = resultado & 0xFFFF;

  // Verificação de Overflow baseada nos bits de sinal para Soma e Subtração
  if (!isPerf && (op == "add" || op == "sub")) {
    bool signA = (valA >> 15) & 1;
    bool signB = (valB >> 15) & 1;
    bool signRes = (resultado16Bits >> 15) & 1;

    if (op == "add") {
      if ((signA == signB) && (signRes != signA)) overflow = true;
    } else if (op == "sub") {
      if ((signA != signB) && (signRes != signA)) overflow = true;
    }
  }

  // Atualiza os pinos físicos dos LEDs
  for (int i = 0; i < 4; i++) {
    int bit = (resultado16Bits >> i) & 1;
    digitalWrite(pinosLeds[i], bit);
  }

  // Geração da resposta web
  String respostaWeb = "<h3>Resultado no Hardware:</h3>";
  respostaWeb += "Operando A: " + strA + " (Decimal: " + String(sA) + ")<br>";
  if (op != "fat") {
    respostaWeb += "Operando B: " + strB + " (Decimal: " + String(sB) + ")<br>";
  }
  
  respostaWeb += "Operação: ";
  if (op == "add") respostaWeb += "Soma (+)";
  else if (op == "sub") respostaWeb += "Subtração (-)";
  else if (op == "mul") respostaWeb += "Multiplicação (*)";
  else if (op == "div") respostaWeb += "Divisão (/)";
  else if (op == "fat") respostaWeb += "Fatorial (!)";
  respostaWeb += "<br>";
  
  respostaWeb += "Saída em 16-bits: <b>";
  for (int i = 15; i >= 0; i--) {
    respostaWeb += String((resultado16Bits >> i) & 1);
  }
  respostaWeb += "</b> (Decimal: " + String((int16_t)resultado16Bits) + ")<br>";

  if (isPerf && (op == "mul" || op == "div" || op == "fat")) {
    respostaWeb += "<hr><b>📊 Estatísticas de Desempenho (Hardware):</b><br>";
    respostaWeb += "Iterações efetuadas: 5<br>";
    respostaWeb += "Tempo Médio: <b>" + String(media, 2) + " µs</b><br>";
    respostaWeb += "Desvio Padrão: <b>" + String(desvioPadrao, 2) + " µs</b><br>";
    respostaWeb += "<small>Vetor de tempos medidos: [";
    for (int i = 0; i < 5; i++) {
      respostaWeb += String(tempos[i]);
      if (i < 4) respostaWeb += ", ";
    }
    respostaWeb += "] µs</small>";
  }

  // Alertas visuais de Erro/Estouro
  if (divByZero) {
    respostaWeb += "<div class='popup-zero'>⚠ ERRO: TENTATIVA DE DIVISÃO POR ZERO!</div>";
  } else if (overflow) {
    respostaWeb += "<div class='popup-overflow'>⚠ OVERFLOW / ESTOURO DE CAPACIDADE!</div>";
  }

  server.send(200, "text/html", respostaWeb);
}

void setup() {
  Serial.begin(115200);

  for (int i = 0; i < 4; i++) {
    pinMode(pinosLeds[i], OUTPUT);
    digitalWrite(pinosLeds[i], LOW);
  }

  WiFi.softAP("Calculadora_ESP32", "12345678");
  Serial.print("IP do WebServer: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/calc", handleCalc);
  
  server.begin();
}

void loop() {
  server.handleClient();
}