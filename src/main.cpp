#include <Arduino.h>
#include <util/atomic.h>

// Definición de estados para la máquina de estados
#define COMBINACION_1 0
#define COMBINACION_2 1
#define COMBINACION_3 2

// Variables globales para el control de tiempo y estados
volatile uint32_t contador_ms = 0; // Cuenta milisegundos en la ISR
uint8_t estado_leds = COMBINACION_1; // Estado inicial de la máquina
uint8_t pulso_valido = 0; // Indica que se presionó con antirrebote y espera soltarse
uint32_t tiempo_ultimo_pulso = 0; // Almacena el tiempo para el antirrebote

void config_TIMER0()
{
  TCCR0A = (1 << WGM01); // Modo CTC
  OCR0A = 249; // 16 MHz / 64 = 250 kHz -> (249 + 1) ticks = 1 ms exacto
  TCCR0B = (1 << CS01) | (1 << CS00); // Prescaler de 64
  TIMSK0 = (1 << OCIE0A); // Habilita interrupción por comparación
}

static uint32_t leer_ms()
{
  uint32_t copia;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
  {
    copia = contador_ms;
  }
  return copia;
}

int main()
{
  // Configura pines D2, D3, D4 y D5 como salidas (0b00111100)
  DDRD |= (1 << PD2) | (1 << PD3) | (1 << PD4) | (1 << PD5);

  // Configura el pin A4 (PC4) como entrada con Pull-up activa
  DDRC &= ~(1 << PC4);
  PORTC |= (1 << PC4);

  config_TIMER0(); // Inicializa el temporizador
  sei(); // Habilita interrupciones globales

  while (1)
  {
    uint32_t ahora = leer_ms();

    // 1. CONTROL DEL PULSADOR (cambia recién al soltar)
    if (bit_is_clear(PINC, PC4)) // Botón presionado (activo en bajo por pull-up)
    {
      if (pulso_valido == 0 && (ahora - tiempo_ultimo_pulso) > 50)
      {
        pulso_valido = 1; // Marca pulsación válida, pero NO cambia el estado aún
        tiempo_ultimo_pulso = ahora;
      }
    }
    else // Botón suelto
    {
      if (pulso_valido == 1 && (ahora - tiempo_ultimo_pulso) > 20)
      {
        estado_leds++; // Cambia de estado recién al soltar
        if (estado_leds > COMBINACION_3)
        {
          estado_leds = COMBINACION_1;
        }
        tiempo_ultimo_pulso = ahora;
        pulso_valido = 0;
      }
    }

    // 2. MÁQUINA DE ESTADOS
    switch (estado_leds)
    {
      case COMBINACION_1:
        // Prenden solo D2 y D4 (Intercalados 1)
        PORTD = (PORTD & 0b11000011) | (0 << PD2) | (1 << PD3) | (0 << PD4) | (1 << PD5);
        break;

      case COMBINACION_2:
        // Prenden solo D3 y D5 (Intercalados 2)
        PORTD = (PORTD & 0b11000011) | (1 << PD2) | (1 << PD3) | (1 << PD4) | (1 << PD5);
        break;

      case COMBINACION_3:
        // Prenden todos los LEDs juntos (D2, D3, D4 y D5)
        PORTD = (PORTD & 0b11000011) | (1 << PD2) | (0 << PD3) | (1 << PD4) | (0 << PD5);
        break;
    }
  }
}

// Incrementa el contador general cada 1ms
ISR(TIMER0_COMPA_vect)
{
  contador_ms++;
}