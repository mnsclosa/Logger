# Logger C++ (Thread-Safe, Runtime Config, Production-Ready)

Este projeto apresenta uma classe de Logger desenvolvida ao longo da minha carreira para uso em ambientes reais de produção, especialmente em sistemas críticos onde a reprodução de erros não é trivial.

## Principais características

- ✔ Ativação automática de log em caso de erro (mesmo quando desabilitado)
- ✔ Gravação temporária com nível máximo para diagnóstico
- ✔ Medição de tempo entre pontos do código (Timer)
- ✔ Alteração dinâmica de parâmetros via arquivo (sem restart)
- ✔ Compatível com Windows e Linux
- ✔ Rotação automática de arquivos por data
- ✔ Controle de concorrência (thread-safe)
- ✔ Baixo impacto em performance

## Objetivo

Fornecer um mecanismo de logging leve, robusto e eficiente, adequado para:

- Sistemas financeiros
- Aplicações multithread
- Ambientes de alta disponibilidade
- Diagnóstico em produção

## Diferenciais

Diferente de loggers tradicionais, este possui:

- Autoativação em cenários de exceção
- Controle dinâmico de comportamento em runtime
- Foco em uso real e não apenas acadêmico

## Funcionamento

### Níveis de log
- `-l0` Sem log
- `-l1` ERRO
- `-l2` WARN
- `-l3` INFO
- `-l4` DEBUG

### Formato de mensagem
- `-tm0` Curta
- `-tm1` Longa (inclui fonte, função e linha)

### Log temporário
- `-tlX` Ativa gravação por X minutos após erro

### Destino
- Console
- Arquivo
- Ambos

### Recursos especiais
- `#TIMERINICIO#` / `#TIMERFIM#`
- `#SEMLF#`

## Observações

O projeto foi projetado com foco em simplicidade e eficiência, mantendo o controle manual de comportamento para evitar overhead desnecessário em ambientes críticos.
