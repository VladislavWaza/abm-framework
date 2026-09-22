#pragma once

namespace abm::core
{

/// Внутренний порядок фаз шага моделирования.
enum class Phase
{
  ParameterUpdate, ///< Пересчёт динамических параметров по выражениям.
  Decision,        ///< Принятие решений агентами (правило модели).
  Adaptation,      ///< Адаптация параметров агентов.
  MemoryUpdate,    ///< Обновление памяти агентов.
  NetworkUpdate,   ///< Перестроение адаптивной сети.
  Statistics,      ///< Сбор метрик.
  ApplyRequests,   ///< Применение отложенных реквестов.
  Sync             ///< Переключение буферов буферизованных компонентов.
}; // enum class Phase

} // namespace abm::core
