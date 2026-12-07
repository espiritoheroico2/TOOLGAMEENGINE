=== fig13_caminho_do_quadro.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <defs>
    <marker id="arrow-gray" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#475569"/>
    </marker>
  </defs>

  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Do comando do jogador até a tela</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">Cada quadro do jogo percorre sete etapas em sequência antes de aparecer no monitor</text>

  <!-- Etapa 1: Entrada -->
  <rect x="65" y="125" width="280" height="170" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <rect x="175" y="140" width="60" height="28" rx="8" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <circle cx="191" cy="154" r="4" fill="#2563eb"/>
  <circle cx="219" cy="154" r="4" fill="#2563eb"/>
  <text x="205" y="195" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">1. Entrada</text>
  <text x="205" y="226" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="205" dy="0">Lê teclado, mouse</tspan>
    <tspan x="205" dy="22">e controle do jogador</tspan>
  </text>

  <line x1="345" y1="210" x2="392" y2="210" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 2: Regras do jogo -->
  <rect x="395" y="125" width="280" height="170" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <rect x="505" y="140" width="60" height="28" rx="6" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <line x1="517" y1="150" x2="553" y2="150" stroke="#2563eb" stroke-width="2"/>
  <line x1="517" y1="158" x2="543" y2="158" stroke="#2563eb" stroke-width="2"/>
  <text x="535" y="195" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">2. Regras do jogo</text>
  <text x="535" y="226" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="535" dy="0">Scripts em C++</tspan>
    <tspan x="535" dy="22">decidem o que muda</tspan>
  </text>

  <line x1="675" y1="210" x2="722" y2="210" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 3: Física Newtoon -->
  <rect x="725" y="125" width="280" height="170" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <circle cx="852" cy="154" r="12" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <rect x="868" y="142" width="22" height="22" rx="3" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="865" y="195" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">3. Física Newtoon</text>
  <text x="865" y="226" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="865" dy="0">Calcula posição</tspan>
    <tspan x="865" dy="22">e colisões dos objetos</tspan>
  </text>

  <line x1="1005" y1="210" x2="1052" y2="210" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 4: Escolha do que desenhar -->
  <rect x="1055" y="125" width="280" height="170" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <polygon points="1172,154 1216,140 1216,168" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1195" y="195" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">4. O que desenhar</text>
  <text x="1195" y="226" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="1195" dy="0">O que a câmera não vê</tspan>
    <tspan x="1195" dy="22">é descartado agora</tspan>
  </text>

  <!-- Conector da etapa 4 para a etapa 5 -->
  <polyline points="1195,295 1195,323 325,323 325,347" fill="none" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 5: Luz e sombra -->
  <rect x="165" y="350" width="320" height="165" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <circle cx="325" cy="378" r="11" fill="#fbbf24" stroke="#d97706" stroke-width="2"/>
  <text x="325" y="416" text-anchor="middle" fill="#92400e" font-size="18" font-weight="bold">5. Luz e sombra</text>
  <text x="325" y="446" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="325" dy="0">Light Prism calcula</tspan>
    <tspan x="325" dy="22">a iluminação da cena</tspan>
  </text>

  <line x1="485" y1="432" x2="537" y2="432" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 6: Efeitos e interface -->
  <rect x="540" y="350" width="320" height="165" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <rect x="680" y="366" width="40" height="24" rx="4" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <line x1="686" y1="378" x2="714" y2="378" stroke="#0d9488" stroke-width="2"/>
  <text x="700" y="416" text-anchor="middle" fill="#115e59" font-size="18" font-weight="bold">6. Efeitos e interface</text>
  <text x="700" y="446" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="700" dy="0">Aplica filtros visuais,</tspan>
    <tspan x="700" dy="22">menus e textos na tela</tspan>
  </text>

  <line x1="860" y1="432" x2="912" y2="432" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-gray)"/>

  <!-- Etapa 7: Tela -->
  <rect x="915" y="350" width="320" height="165" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <rect x="1053" y="364" width="44" height="26" rx="3" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <line x1="1065" y1="394" x2="1085" y2="394" stroke="#0d9488" stroke-width="3"/>
  <text x="1075" y="416" text-anchor="middle" fill="#115e59" font-size="18" font-weight="bold">7. Tela</text>
  <text x="1075" y="446" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="1075" dy="0">Imagem pronta é</tspan>
    <tspan x="1075" dy="22">exibida no monitor</tspan>
  </text>

  <!-- Régua de tempo -->
  <rect x="65" y="545" width="1270" height="125" rx="12" fill="#eef1f6" stroke="#475569" stroke-width="2"/>
  <text x="90" y="576" fill="#0f172a" font-size="18" font-weight="bold">Régua de tempo: tudo precisa caber dentro de um quadro</text>

  <text x="90" y="614" fill="#115e59" font-size="16" font-weight="bold">120 quadros/s</text>
  <rect x="250" y="596" width="415" height="24" rx="6" fill="#0d9488"/>
  <text x="680" y="614" fill="#0f172a" font-size="16" font-weight="bold">8,3 ms</text>

  <text x="90" y="650" fill="#1e3a8a" font-size="16" font-weight="bold">60 quadros/s</text>
  <rect x="250" y="632" width="830" height="24" rx="6" fill="#2563eb"/>
  <text x="1095" y="650" fill="#0f172a" font-size="16" font-weight="bold">16,7 ms</text>
</svg>

=== fig14_luz_volumetrica.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <defs>
    <marker id="arrow-orange" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#d97706"/>
    </marker>
    <marker id="arrow-green" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#0d9488"/>
    </marker>
  </defs>

  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Como o feixe de luz nasce</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">A câmera testa pontos no ar contra o mapa de sombra para formar raios de luz visíveis</text>

  <!-- Cena de lado -->
  <rect x="40" y="115" width="810" height="555" rx="12" fill="#ffffff" stroke="#475569" stroke-width="2"/>

  <!-- Área escura dentro da sala -->
  <rect x="310" y="150" width="520" height="450" fill="#1e293b"/>

  <!-- Feixe de luz entrando pela janela -->
  <polygon points="310,260 830,479 830,600 500,600 310,390" fill="#fde68a" fill-opacity="0.5"/>
  <line x1="150" y1="193" x2="830" y2="479" stroke="#d97706" stroke-width="2" stroke-dasharray="6,6"/>
  <line x1="142" y1="205" x2="500" y2="600" stroke="#d97706" stroke-width="2" stroke-dasharray="6,6"/>

  <!-- Sol fora da sala -->
  <circle cx="120" cy="180" r="34" fill="#fbbf24" stroke="#d97706" stroke-width="2.5"/>
  <line x1="120" y1="130" x2="120" y2="140" stroke="#d97706" stroke-width="3"/>
  <line x1="70" y1="180" x2="80" y2="180" stroke="#d97706" stroke-width="3"/>
  <line x1="85" y1="145" x2="93" y2="153" stroke="#d97706" stroke-width="3"/>
  <text x="120" y="238" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Sol</text>

  <!-- Parede, teto e chão -->
  <rect x="280" y="135" width="550" height="18" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="280" y="135" width="30" height="125" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="280" y="390" width="30" height="210" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="280" y="600" width="550" height="22" fill="#64748b" stroke="#475569" stroke-width="2"/>

  <text x="200" y="195" fill="#334155" font-size="16" font-weight="bold">Parede</text>
  <text x="200" y="332" fill="#92400e" font-size="16" font-weight="bold">Janela</text>
  <text x="680" y="575" text-anchor="middle" fill="#fef3c7" font-size="17" font-weight="bold">Feixe de luz</text>

  <!-- Câmera -->
  <rect x="745" y="220" width="52" height="34" rx="6" fill="#0d9488" stroke="#115e59" stroke-width="2"/>
  <polygon points="745,230 725,220 725,254 745,244" fill="#14b8a6" stroke="#115e59" stroke-width="2"/>
  <text x="770" y="205" text-anchor="middle" fill="#ffffff" font-size="16" font-weight="bold">Câmera</text>

  <!-- Raio da câmera -->
  <line x1="725" y1="242" x2="365" y2="515" stroke="#2dd4bf" stroke-width="3" marker-end="url(#arrow-green)"/>
  <text x="580" y="275" fill="#99f6e4" font-size="16" font-weight="bold">Raio da câmera</text>

  <!-- Pontos ao longo do raio -->
  <!-- Ponto escuro (parede bloqueia) -->
  <circle cx="655" cy="295" r="9" fill="#334155" stroke="#cbd5e1" stroke-width="2.5"/>
  <circle cx="600" cy="337" r="9" fill="#334155" stroke="#cbd5e1" stroke-width="2.5"/>
  <!-- Ponto claro (sol alcança) -->
  <circle cx="535" cy="386" r="10" fill="#fbbf24" stroke="#ffffff" stroke-width="2.5"/>
  <circle cx="475" cy="432" r="10" fill="#fbbf24" stroke="#ffffff" stroke-width="2.5"/>
  <!-- Ponto escuro abaixo do feixe -->
  <circle cx="405" cy="485" r="9" fill="#334155" stroke="#cbd5e1" stroke-width="2.5"/>

  <!-- Legenda da cena -->
  <circle cx="80" cy="645" r="9" fill="#fbbf24" stroke="#d97706" stroke-width="2"/>
  <text x="100" y="651" fill="#0f172a" font-size="16">Ponto claro: o sol alcança</text>

  <circle cx="385" cy="645" r="9" fill="#334155" stroke="#475569" stroke-width="2"/>
  <text x="405" y="651" fill="#0f172a" font-size="16">Ponto escuro: a parede bloqueia</text>

  <!-- Passos numerados à direita -->
  <rect x="880" y="115" width="480" height="128" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="905" y="148" fill="#115e59" font-size="18" font-weight="bold">1. Raio sai da câmera</text>
  <text x="905" y="180" fill="#1e293b" font-size="16">
    <tspan x="905" dy="0">O raio avança pelo ar e para em</tspan>
    <tspan x="905" dy="24">vários pontos ao longo do caminho.</tspan>
  </text>

  <rect x="880" y="263" width="480" height="128" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <text x="905" y="296" fill="#92400e" font-size="18" font-weight="bold">2. Consulta o mapa de sombra</text>
  <text x="905" y="328" fill="#1e293b" font-size="16">
    <tspan x="905" dy="0">Em cada ponto, o mapa responde</tspan>
    <tspan x="905" dy="24">se o sol chega ali ou se há parede.</tspan>
  </text>

  <rect x="880" y="411" width="480" height="128" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <text x="905" y="444" fill="#92400e" font-size="18" font-weight="bold">3. Soma o brilho</text>
  <text x="905" y="476" fill="#1e293b" font-size="16">
    <tspan x="905" dy="0">Os pontos iluminados somam brilho,</tspan>
    <tspan x="905" dy="24">e o feixe ganha a forma da janela.</tspan>
  </text>

  <rect x="880" y="559" width="480" height="111" rx="12" fill="#eef1f6" stroke="#475569" stroke-width="2"/>
  <text x="905" y="592" fill="#0f172a" font-size="18" font-weight="bold">Nota de desempenho</text>
  <text x="905" y="622" fill="#1e293b" font-size="16">
    <tspan x="905" dy="0">Calculado em meia resolução,</tspan>
    <tspan x="905" dy="24">sem precisar de ray tracing.</tspan>
  </text>
</svg>

=== fig15_sondas_gi.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <defs>
    <marker id="arrow-red" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#e11d48"/>
    </marker>
    <marker id="arrow-sun" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#d97706"/>
    </marker>
  </defs>

  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Sondas de luz: a luz que bate e volta</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">Pontos no espaço guardam a cor da luz indireta para iluminar cantos sem sol direto</text>

  <!-- Cena de lado da sala -->
  <rect x="40" y="115" width="800" height="555" rx="12" fill="#ffffff" stroke="#475569" stroke-width="2"/>

  <!-- Interior da sala -->
  <rect x="200" y="160" width="585" height="440" fill="#334155"/>

  <!-- Sol e feixe entrando pela janela -->
  <circle cx="105" cy="175" r="30" fill="#fbbf24" stroke="#d97706" stroke-width="2.5"/>
  <text x="105" y="228" text-anchor="middle" fill="#92400e" font-size="16" font-weight="bold">Sol</text>

  <polygon points="200,235 785,425 785,555 200,360" fill="#fef08a" fill-opacity="0.35"/>
  <line x1="130" y1="210" x2="775" y2="422" stroke="#d97706" stroke-width="2.5" marker-end="url(#arrow-sun)"/>

  <!-- Paredes, teto e chão -->
  <rect x="175" y="140" width="635" height="20" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="175" y="140" width="25" height="95" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="175" y="360" width="25" height="240" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="175" y="600" width="635" height="22" fill="#64748b" stroke="#475569" stroke-width="2"/>

  <!-- Parede vermelha -->
  <rect x="785" y="160" width="25" height="440" fill="#e11d48" stroke="#9f1239" stroke-width="2"/>
  <text x="695" y="190" text-anchor="middle" fill="#fecdd3" font-size="16" font-weight="bold">Parede vermelha</text>
  <text x="115" y="305" text-anchor="middle" fill="#92400e" font-size="16" font-weight="bold">Janela</text>

  <!-- Luz rebatida da parede vermelha -->
  <line x1="780" y1="440" x2="725" y2="395" stroke="#fb7185" stroke-width="2.5" marker-end="url(#arrow-red)"/>
  <line x1="780" y1="485" x2="725" y2="515" stroke="#fb7185" stroke-width="2.5" marker-end="url(#arrow-red)"/>

  <!-- Grade de sondas (5 colunas x 3 linhas) -->
  <!-- Linha 1 (y=240) -->
  <circle cx="270" cy="240" r="11" fill="#fde047" stroke="#ffffff" stroke-width="2"/>
  <circle cx="390" cy="240" r="11" fill="#fde047" stroke="#ffffff" stroke-width="2"/>
  <circle cx="510" cy="240" r="11" fill="#94a3b8" stroke="#ffffff" stroke-width="2"/>
  <circle cx="630" cy="240" r="11" fill="#fda4af" stroke="#ffffff" stroke-width="2"/>
  <circle cx="735" cy="240" r="11" fill="#fb7185" stroke="#ffffff" stroke-width="2"/>

  <!-- Linha 2 (y=385) -->
  <circle cx="270" cy="385" r="11" fill="#fde047" stroke="#ffffff" stroke-width="2"/>
  <circle cx="390" cy="385" r="11" fill="#fde047" stroke="#ffffff" stroke-width="2"/>
  <circle cx="510" cy="385" r="11" fill="#fde047" stroke="#ffffff" stroke-width="2"/>
  <!-- Sonda destacada com raios curtos -->
  <line x1="630" y1="385" x2="630" y2="345" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="630" y2="425" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="590" y2="385" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="670" y2="385" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="602" y2="357" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="658" y2="357" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="602" y2="413" stroke="#ffffff" stroke-width="2"/>
  <line x1="630" y1="385" x2="658" y2="413" stroke="#ffffff" stroke-width="2"/>
  <circle cx="630" cy="385" r="13" fill="#fb7185" stroke="#ffffff" stroke-width="2.5"/>
  <circle cx="735" cy="385" r="11" fill="#e11d48" stroke="#ffffff" stroke-width="2"/>

  <!-- Linha 3 (y=530) -->
  <circle cx="270" cy="530" r="11" fill="#1e293b" stroke="#94a3b8" stroke-width="2"/>
  <circle cx="390" cy="530" r="11" fill="#1e293b" stroke="#94a3b8" stroke-width="2"/>
  <circle cx="510" cy="530" r="11" fill="#64748b" stroke="#cbd5e1" stroke-width="2"/>
  <circle cx="630" cy="530" r="11" fill="#fda4af" stroke="#ffffff" stroke-width="2"/>
  <circle cx="735" cy="530" r="11" fill="#e11d48" stroke="#ffffff" stroke-width="2"/>

  <text x="630" y="330" text-anchor="middle" fill="#ffffff" font-size="15" font-weight="bold">Raios curtos</text>

  <!-- Legenda da cena -->
  <circle cx="75" cy="645" r="9" fill="#fde047" stroke="#d97706" stroke-width="2"/>
  <text x="93" y="651" fill="#0f172a" font-size="16">Luz direta</text>

  <circle cx="235" cy="645" r="9" fill="#e11d48" stroke="#9f1239" stroke-width="2"/>
  <text x="253" y="651" fill="#0f172a" font-size="16">Perto da parede vermelha</text>

  <circle cx="515" cy="645" r="9" fill="#1e293b" stroke="#475569" stroke-width="2"/>
  <text x="533" y="651" fill="#0f172a" font-size="16">Longe da janela (escura)</text>

  <!-- Blocos explicativos à direita -->
  <rect x="865" y="115" width="495" height="120" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <text x="890" y="148" fill="#1e3a8a" font-size="18" font-weight="bold">Thread de CPU em segundo plano</text>
  <text x="890" y="180" fill="#1e293b" font-size="16">
    <tspan x="890" dy="0">Calcula e atualiza as sondas aos poucos,</tspan>
    <tspan x="890" dy="24">sem travar o quadro do jogo.</tspan>
  </text>

  <rect x="865" y="255" width="495" height="120" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="890" y="288" fill="#115e59" font-size="18" font-weight="bold">GPU lê só as 8 sondas vizinhas</text>
  <text x="890" y="320" fill="#1e293b" font-size="16">
    <tspan x="890" dy="0">Para cada ponto na tela, a GPU mistura</tspan>
    <tspan x="890" dy="24">a luz das 8 sondas ao redor dele.</tspan>
  </text>

  <rect x="865" y="395" width="495" height="120" rx="12" fill="#eef1f6" stroke="#475569" stroke-width="2"/>
  <text x="890" y="428" fill="#0f172a" font-size="18" font-weight="bold">Cena parada: o cálculo para</text>
  <text x="890" y="460" fill="#1e293b" font-size="16">
    <tspan x="890" dy="0">Se nada se move na sala, as sondas</tspan>
    <tspan x="890" dy="24">não precisam ser recalculadas.</tspan>
  </text>

  <rect x="865" y="535" width="495" height="135" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <text x="890" y="568" fill="#92400e" font-size="18" font-weight="bold">Tamanho da grade</text>
  <text x="890" y="600" fill="#1e293b" font-size="16">
    <tspan x="890" dy="0">Grade de 16 × 8 × 16 sondas (2.048 no total),</tspan>
    <tspan x="890" dy="24">com 2 metros de distância entre elas.</tspan>
  </text>
</svg>

=== fig16_gtao.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <defs>
    <marker id="arrow-pipe" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#475569"/>
    </marker>
  </defs>

  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Oclusão ambiente: por que os cantos escurecem</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">Quanto mais obstáculos bloqueiam o céu ao redor de um ponto, mais escuro ele fica</text>

  <!-- Corte 1: Chão aberto -->
  <rect x="50" y="110" width="625" height="335" rx="12" fill="#ffffff" stroke="#475569" stroke-width="2"/>
  <text x="80" y="148" fill="#0f172a" font-size="19" font-weight="bold">Ponto no chão aberto</text>
  <rect x="515" y="124" width="135" height="36" rx="8" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="582" y="148" text-anchor="middle" fill="#115e59" font-size="16" font-weight="bold">Claro</text>

  <!-- Semicírculo aberto do céu -->
  <path d="M 212 375 A 150 150 0 0 1 512 375 Z" fill="#fef3c7" stroke="#d97706" stroke-width="2" stroke-dasharray="6,5"/>
  <!-- Raios livres -->
  <line x1="362" y1="375" x2="235" y2="295" stroke="#d97706" stroke-width="2"/>
  <line x1="362" y1="375" x2="290" y2="245" stroke="#d97706" stroke-width="2"/>
  <line x1="362" y1="375" x2="362" y2="225" stroke="#d97706" stroke-width="2"/>
  <line x1="362" y1="375" x2="434" y2="245" stroke="#d97706" stroke-width="2"/>
  <line x1="362" y1="375" x2="489" y2="295" stroke="#d97706" stroke-width="2"/>

  <!-- Chão -->
  <rect x="100" y="375" width="525" height="22" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <circle cx="362" cy="375" r="8" fill="#fbbf24" stroke="#92400e" stroke-width="2"/>
  <text x="362" y="205" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Vê o céu inteiro</text>
  <text x="362" y="424" text-anchor="middle" fill="#334155" font-size="16">Chão aberto</text>

  <!-- Corte 2: Canto entre chão e parede -->
  <rect x="725" y="110" width="625" height="335" rx="12" fill="#ffffff" stroke="#475569" stroke-width="2"/>
  <text x="755" y="148" fill="#0f172a" font-size="19" font-weight="bold">Ponto no canto (chão e parede)</text>
  <rect x="1180" y="124" width="145" height="36" rx="8" fill="#ffe9ee" stroke="#e11d48" stroke-width="2"/>
  <text x="1252" y="148" text-anchor="middle" fill="#be123c" font-size="16" font-weight="bold">Mais escuro</text>

  <!-- Área bloqueada pela parede -->
  <path d="M 885 375 L 885 225 A 150 150 0 0 1 1110 250 L 960 375 Z" fill="#e2e8f0" stroke="#94a3b8" stroke-width="1.5"/>
  <!-- Fatia visível do céu (menor ângulo) -->
  <path d="M 960 375 L 1065 268 A 150 150 0 0 1 1110 375 Z" fill="#fef3c7" stroke="#d97706" stroke-width="2" stroke-dasharray="6,5"/>
  <line x1="960" y1="375" x2="1075" y2="285" stroke="#d97706" stroke-width="2"/>
  <line x1="960" y1="375" x2="1098" y2="330" stroke="#d97706" stroke-width="2"/>
  <!-- Raios bloqueados -->
  <line x1="960" y1="375" x2="960" y2="270" stroke="#94a3b8" stroke-width="2" stroke-dasharray="4,4"/>

  <!-- Parede e chão -->
  <rect x="936" y="185" width="24" height="190" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <rect x="815" y="375" width="465" height="22" fill="#64748b" stroke="#475569" stroke-width="2"/>
  <circle cx="960" cy="375" r="8" fill="#475569" stroke="#0f172a" stroke-width="2"/>

  <text x="1135" y="220" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Vê só uma fatia do céu</text>
  <text x="1135" y="244" text-anchor="middle" fill="#475569" font-size="15">(ângulo menor)</text>
  <text x="1085" y="424" text-anchor="middle" fill="#334155" font-size="16">Canto com parede</text>

  <!-- Passos do GTAO abaixo -->
  <text x="50" y="492" fill="#0f172a" font-size="18" font-weight="bold">Passos do GTAO em cada quadro:</text>

  <rect x="50" y="515" width="225" height="125" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <text x="162" y="572" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">
    <tspan x="162" dy="0">Profundidade</tspan>
    <tspan x="162" dy="24">da tela</tspan>
  </text>

  <line x1="275" y1="577" x2="307" y2="577" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-pipe)"/>

  <rect x="310" y="515" width="235" height="125" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="427" y="572" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">
    <tspan x="427" dy="0">GTAO em meia</tspan>
    <tspan x="427" dy="24">resolução</tspan>
  </text>

  <line x1="545" y1="577" x2="577" y2="577" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-pipe)"/>

  <rect x="580" y="515" width="215" height="125" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="687" y="572" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">
    <tspan x="687" dy="0">Filtro para</tspan>
    <tspan x="687" dy="24">suavizar</tspan>
  </text>

  <line x1="795" y1="577" x2="827" y2="577" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-pipe)"/>

  <rect x="830" y="515" width="235" height="125" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="947" y="572" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">
    <tspan x="947" dy="0">Volta à</tspan>
    <tspan x="947" dy="24">resolução cheia</tspan>
  </text>

  <line x1="1065" y1="577" x2="1097" y2="577" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-pipe)"/>

  <rect x="1100" y="515" width="250" height="125" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <text x="1225" y="572" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">
    <tspan x="1225" dy="0">Entra só na</tspan>
    <tspan x="1225" dy="24">luz ambiente</tspan>
  </text>
</svg>

=== fig17_script_cpp_hotreload.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <defs>
    <marker id="arrow-main" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#475569"/>
    </marker>
    <marker id="arrow-err" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto-start-reverse">
      <path d="M 0 1 L 10 5 L 0 9 z" fill="#e11d48"/>
    </marker>
  </defs>

  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Do código ao jogo sem fechar o editor</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">Alterações em C++ são compiladas e trocadas em tempo real, com proteção contra falhas</text>

  <!-- Fluxo principal -->
  <rect x="45" y="125" width="235" height="135" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <text x="162" y="165" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">1. Escrever código</text>
  <text x="162" y="198" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="162" dy="0">Script em C++</tspan>
    <tspan x="162" dy="22">no seu editor</tspan>
  </text>

  <line x1="280" y1="192" x2="317" y2="192" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-main)"/>

  <rect x="320" y="125" width="180" height="135" rx="12" fill="#eef1f6" stroke="#475569" stroke-width="2"/>
  <text x="410" y="165" text-anchor="middle" fill="#0f172a" font-size="18" font-weight="bold">2. Salvar</text>
  <text x="410" y="202" text-anchor="middle" fill="#1e293b" font-size="17" font-weight="bold">Ctrl+S</text>

  <line x1="500" y1="192" x2="537" y2="192" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-main)"/>

  <rect x="540" y="125" width="260" height="135" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <text x="670" y="165" text-anchor="middle" fill="#1e3a8a" font-size="18" font-weight="bold">3. Compilar (MSVC)</text>
  <text x="670" y="198" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="670" dy="0">Em segundo plano,</tspan>
    <tspan x="670" dy="22">sem travar o editor</tspan>
  </text>

  <line x1="800" y1="192" x2="837" y2="192" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-main)"/>

  <rect x="840" y="125" width="210" height="135" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="945" y="165" text-anchor="middle" fill="#115e59" font-size="18" font-weight="bold">4. DLL nova</text>
  <text x="945" y="198" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="945" dy="0">Código pronto</tspan>
    <tspan x="945" dy="22">para carregar</tspan>
  </text>

  <line x1="1050" y1="192" x2="1087" y2="192" stroke="#475569" stroke-width="2.5" marker-end="url(#arrow-main)"/>

  <rect x="1090" y="125" width="265" height="135" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="1222" y="165" text-anchor="middle" fill="#115e59" font-size="18" font-weight="bold">5. Troca no jogo</text>
  <text x="1222" y="198" text-anchor="middle" fill="#1e293b" font-size="16">
    <tspan x="1222" dy="0">Novo script entra</tspan>
    <tspan x="1222" dy="22">sem fechar o editor</tspan>
  </text>

  <!-- Ramo de erro de compilação -->
  <polyline points="670,260 670,315 390,315 390,362" fill="none" stroke="#e11d48" stroke-width="2.5" marker-end="url(#arrow-err)"/>
  <text x="530" y="305" text-anchor="middle" fill="#be123c" font-size="16" font-weight="bold">Se houver erro de compilação</text>

  <rect x="115" y="365" width="550" height="145" rx="12" fill="#ffe9ee" stroke="#e11d48" stroke-width="2"/>
  <text x="145" y="400" fill="#be123c" font-size="18" font-weight="bold">Erro de compilação</text>
  <text x="145" y="432" fill="#1e293b" font-size="16">
    <tspan x="145" dy="0">• O script anterior continua rodando no jogo.</tspan>
    <tspan x="145" dy="26">• A mensagem de erro aparece no Console.</tspan>
    <tspan x="145" dy="26">• O trabalho aberto não é perdido.</tspan>
  </text>

  <!-- Ramo de falha ao executar -->
  <polyline points="1222,260 1222,315 1020,315 1020,362" fill="none" stroke="#e11d48" stroke-width="2.5" marker-end="url(#arrow-err)"/>
  <text x="1120" y="305" text-anchor="middle" fill="#be123c" font-size="16" font-weight="bold">Se falhar ao executar</text>

  <rect x="735" y="365" width="550" height="145" rx="12" fill="#ffe9ee" stroke="#e11d48" stroke-width="2"/>
  <text x="765" y="400" fill="#be123c" font-size="18" font-weight="bold">Falha ao executar (TOOL-C005)</text>
  <text x="765" y="432" fill="#1e293b" font-size="16">
    <tspan x="765" dy="0">• Aparece o aviso TOOL-C005 na tela.</tspan>
    <tspan x="765" dy="26">• O script problemático é parado com segurança.</tspan>
    <tspan x="765" dy="26">• O editor continua aberto para você corrigir.</tspan>
  </text>

  <!-- Nota de apoio embaixo -->
  <rect x="115" y="550" width="1170" height="95" rx="12" fill="#eef1f6" stroke="#475569" stroke-width="2"/>
  <text x="700" y="586" text-anchor="middle" fill="#0f172a" font-size="18" font-weight="bold">Ciclo seguro de desenvolvimento</text>
  <text x="700" y="618" text-anchor="middle" fill="#1e293b" font-size="16">Em qualquer falha, basta ajustar o código C++ e apertar Ctrl+S novamente.</text>
</svg>

=== fig18_por_onde_ler.svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1400 700" width="1400" height="700" font-family="Segoe UI, Arial, sans-serif">
  <rect x="0" y="0" width="1400" height="700" fill="#f8faff"/>
  <rect x="0" y="0" width="1400" height="82" fill="#16294d"/>
  <text x="30" y="36" fill="#ffffff" font-size="22" font-weight="bold">Por onde começar a leitura</text>
  <text x="30" y="62" fill="#c7d6f2" font-size="16">Escolha a trilha que combina com o seu objetivo e siga os capítulos indicados</text>

  <!-- Trilha 1: Quero criar um jogo -->
  <rect x="60" y="115" width="400" height="550" rx="12" fill="#e3f9f4" stroke="#0d9488" stroke-width="2"/>
  <text x="260" y="155" text-anchor="middle" fill="#115e59" font-size="20" font-weight="bold">Quero criar um jogo</text>
  <text x="260" y="183" text-anchor="middle" fill="#1e293b" font-size="16">Foco em montar fases e jogar</text>

  <rect x="95" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="172" y="245" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 1</text>

  <rect x="270" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="347" y="245" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 10</text>

  <rect x="95" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="172" y="310" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 11</text>

  <rect x="270" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="347" y="310" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 12</text>

  <rect x="95" y="345" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="172" y="375" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 17</text>

  <rect x="270" y="345" width="155" height="48" rx="10" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="347" y="375" text-anchor="middle" fill="#115e59" font-size="17" font-weight="bold">Capítulo 18</text>

  <rect x="85" y="495" width="350" height="145" rx="12" fill="#ffffff" stroke="#0d9488" stroke-width="2"/>
  <text x="110" y="528" fill="#115e59" font-size="17" font-weight="bold">No fim você vai saber:</text>
  <text x="110" y="560" fill="#1e293b" font-size="16">
    <tspan x="110" dy="0">Montar uma cena completa,</tspan>
    <tspan x="110" dy="24">colocar luzes, física e regras</tspan>
    <tspan x="110" dy="24">sem mexer no núcleo da engine.</tspan>
  </text>

  <!-- Trilha 2: Quero entender a imagem -->
  <rect x="500" y="115" width="400" height="550" rx="12" fill="#fff5e0" stroke="#d97706" stroke-width="2"/>
  <text x="700" y="155" text-anchor="middle" fill="#92400e" font-size="20" font-weight="bold">Quero entender a imagem</text>
  <text x="700" y="183" text-anchor="middle" fill="#1e293b" font-size="16">Foco em luz, sombra e visual</text>

  <rect x="535" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="612" y="245" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Capítulo 4</text>

  <rect x="710" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="787" y="245" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Capítulo 5</text>

  <rect x="535" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="612" y="310" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Capítulo 24</text>

  <rect x="710" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="787" y="310" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Capítulo 13</text>

  <rect x="622" y="345" width="155" height="48" rx="10" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="700" y="375" text-anchor="middle" fill="#92400e" font-size="17" font-weight="bold">Capítulo 16</text>

  <rect x="525" y="495" width="350" height="145" rx="12" fill="#ffffff" stroke="#d97706" stroke-width="2"/>
  <text x="550" y="528" fill="#92400e" font-size="17" font-weight="bold">No fim você vai saber:</text>
  <text x="550" y="560" fill="#1e293b" font-size="16">
    <tspan x="550" dy="0">Como a engine transforma</tspan>
    <tspan x="550" dy="24">modelos 3D, luzes e sombras</tspan>
    <tspan x="550" dy="24">na imagem final do monitor.</tspan>
  </text>

  <!-- Trilha 3: Quero programar a engine -->
  <rect x="940" y="115" width="400" height="550" rx="12" fill="#eaf2ff" stroke="#2563eb" stroke-width="2"/>
  <text x="1140" y="155" text-anchor="middle" fill="#1e3a8a" font-size="20" font-weight="bold">Quero programar a engine</text>
  <text x="1140" y="183" text-anchor="middle" fill="#1e293b" font-size="16">Foco em arquitetura e C++</text>

  <rect x="975" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1052" y="245" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 2</text>

  <rect x="1150" y="215" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1227" y="245" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 3</text>

  <rect x="975" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1052" y="310" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 7</text>

  <rect x="1150" y="280" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1227" y="310" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 9</text>

  <rect x="975" y="345" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1052" y="375" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 14</text>

  <rect x="1150" y="345" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1227" y="375" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 20</text>

  <rect x="975" y="410" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1052" y="440" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 21</text>

  <rect x="1150" y="410" width="155" height="48" rx="10" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="1227" y="440" text-anchor="middle" fill="#1e3a8a" font-size="17" font-weight="bold">Capítulo 22</text>

  <rect x="965" y="495" width="350" height="145" rx="12" fill="#ffffff" stroke="#2563eb" stroke-width="2"/>
  <text x="990" y="528" fill="#1e3a8a" font-size="17" font-weight="bold">No fim você vai saber:</text>
  <text x="990" y="560" fill="#1e293b" font-size="16">
    <tspan x="990" dy="0">Como os sistemas internos</tspan>
    <tspan x="990" dy="24">conversam em C++ e como</tspan>
    <tspan x="990" dy="24">estender a própria engine.</tspan>
  </text>
</svg>
