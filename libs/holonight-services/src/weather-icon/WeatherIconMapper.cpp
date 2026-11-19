#include "WeatherIconMapper.h"
const QList<WeatherCondition>& WeatherIconMapper::catalogue() {
  static const QList<WeatherCondition> entries{
      {
          .provider = QStringLiteral("openweather"),
          .code = 200,
          .description = QStringLiteral("thunderstorm with light rain"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 201,
          .description = QStringLiteral("thunderstorm with rain"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 202,
          .description = QStringLiteral("thunderstorm with heavy rain"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 210,
          .description = QStringLiteral("light thunderstorm"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 211,
          .description = QStringLiteral("thunderstorm"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 212,
          .description = QStringLiteral("heavy thunderstorm"),
          .artwork = QStringLiteral("severe-thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 221,
          .description = QStringLiteral("ragged thunderstorm"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 230,
          .description = QStringLiteral("thunderstorm with light drizzle"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 231,
          .description = QStringLiteral("thunderstorm with drizzle"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 232,
          .description = QStringLiteral("thunderstorm with heavy drizzle"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 300,
          .description = QStringLiteral("light intensity drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 301,
          .description = QStringLiteral("drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 302,
          .description = QStringLiteral("heavy intensity drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 310,
          .description = QStringLiteral("light intensity drizzle rain"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 311,
          .description = QStringLiteral("drizzle rain"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 312,
          .description = QStringLiteral("heavy intensity drizzle rain"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 313,
          .description = QStringLiteral("shower rain and drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 314,
          .description = QStringLiteral("heavy shower rain and drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 321,
          .description = QStringLiteral("shower drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 500,
          .description = QStringLiteral("light rain"),
          .artwork = QStringLiteral("rainy"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 501,
          .description = QStringLiteral("moderate rain"),
          .artwork = QStringLiteral("rainy"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 502,
          .description = QStringLiteral("heavy intensity rain"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 503,
          .description = QStringLiteral("very heavy rain"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 504,
          .description = QStringLiteral("extreme rain"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 511,
          .description = QStringLiteral("freezing rain"),
          .artwork = QStringLiteral("freezing-rain"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 520,
          .description = QStringLiteral("light intensity shower rain"),
          .artwork = QStringLiteral("rain-showers"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 521,
          .description = QStringLiteral("shower rain"),
          .artwork = QStringLiteral("rain-showers"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 522,
          .description = QStringLiteral("heavy intensity shower rain"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 531,
          .description = QStringLiteral("ragged shower rain"),
          .artwork = QStringLiteral("rain-showers"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 600,
          .description = QStringLiteral("light snow"),
          .artwork = QStringLiteral("snow"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 601,
          .description = QStringLiteral("snow"),
          .artwork = QStringLiteral("snow"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 602,
          .description = QStringLiteral("heavy snow"),
          .artwork = QStringLiteral("heavy-snow"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 611,
          .description = QStringLiteral("sleet"),
          .artwork = QStringLiteral("sleet"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 612,
          .description = QStringLiteral("light shower sleet"),
          .artwork = QStringLiteral("sleet"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 613,
          .description = QStringLiteral("shower sleet"),
          .artwork = QStringLiteral("sleet"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 615,
          .description = QStringLiteral("light rain and snow"),
          .artwork = QStringLiteral("rain-snow-mix"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 616,
          .description = QStringLiteral("rain and snow"),
          .artwork = QStringLiteral("rain-snow-mix"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 620,
          .description = QStringLiteral("light shower snow"),
          .artwork = QStringLiteral("snow-showers"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 621,
          .description = QStringLiteral("shower snow"),
          .artwork = QStringLiteral("snow-showers"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 622,
          .description = QStringLiteral("heavy shower snow"),
          .artwork = QStringLiteral("heavy-snow"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 701,
          .description = QStringLiteral("mist"),
          .artwork = QStringLiteral("fog"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 711,
          .description = QStringLiteral("smoke"),
          .artwork = QStringLiteral("smoke"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 721,
          .description = QStringLiteral("haze"),
          .artwork = QStringLiteral("fog"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 731,
          .description = QStringLiteral("sand/dust whirls"),
          .artwork = QStringLiteral("dust-sand"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 741,
          .description = QStringLiteral("fog"),
          .artwork = QStringLiteral("fog"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 751,
          .description = QStringLiteral("sand"),
          .artwork = QStringLiteral("dust-sand"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 761,
          .description = QStringLiteral("dust"),
          .artwork = QStringLiteral("dust-sand"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 762,
          .description = QStringLiteral("volcanic ash"),
          .artwork = QStringLiteral("volcanic-ash"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 771,
          .description = QStringLiteral("squalls"),
          .artwork = QStringLiteral("windy"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 781,
          .description = QStringLiteral("tornado"),
          .artwork = QStringLiteral("tornado"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 800,
          .description = QStringLiteral("clear sky"),
          .artwork = QStringLiteral("sunny"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 801,
          .description = QStringLiteral("few clouds"),
          .artwork = QStringLiteral("mostly-sunny"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 802,
          .description = QStringLiteral("scattered clouds"),
          .artwork = QStringLiteral("partly-cloudy"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 803,
          .description = QStringLiteral("broken clouds"),
          .artwork = QStringLiteral("mostly-cloudy"),
      },
      {
          .provider = QStringLiteral("openweather"),
          .code = 804,
          .description = QStringLiteral("overcast clouds"),
          .artwork = QStringLiteral("overcast"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 0,
          .description = QStringLiteral("Clear sky"),
          .artwork = QStringLiteral("sunny"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 1,
          .description = QStringLiteral("Mainly clear"),
          .artwork = QStringLiteral("mostly-sunny"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 2,
          .description = QStringLiteral("Partly cloudy"),
          .artwork = QStringLiteral("partly-cloudy"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 3,
          .description = QStringLiteral("Overcast"),
          .artwork = QStringLiteral("overcast"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 45,
          .description = QStringLiteral("Fog"),
          .artwork = QStringLiteral("fog"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 48,
          .description = QStringLiteral("Depositing rime fog"),
          .artwork = QStringLiteral("fog"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 51,
          .description = QStringLiteral("Light drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 53,
          .description = QStringLiteral("Moderate drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 55,
          .description = QStringLiteral("Dense drizzle"),
          .artwork = QStringLiteral("drizzle"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 56,
          .description = QStringLiteral("Light freezing drizzle"),
          .artwork = QStringLiteral("freezing-drizzle"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 57,
          .description = QStringLiteral("Dense freezing drizzle"),
          .artwork = QStringLiteral("freezing-drizzle"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 61,
          .description = QStringLiteral("Slight rain"),
          .artwork = QStringLiteral("rainy"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 63,
          .description = QStringLiteral("Moderate rain"),
          .artwork = QStringLiteral("rainy"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 65,
          .description = QStringLiteral("Heavy rain"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 66,
          .description = QStringLiteral("Light freezing rain"),
          .artwork = QStringLiteral("freezing-rain"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 67,
          .description = QStringLiteral("Heavy freezing rain"),
          .artwork = QStringLiteral("freezing-rain"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 71,
          .description = QStringLiteral("Slight snow fall"),
          .artwork = QStringLiteral("snow"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 73,
          .description = QStringLiteral("Moderate snow fall"),
          .artwork = QStringLiteral("snow"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 75,
          .description = QStringLiteral("Heavy snow fall"),
          .artwork = QStringLiteral("heavy-snow"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 77,
          .description = QStringLiteral("Snow grains"),
          .artwork = QStringLiteral("snow"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 80,
          .description = QStringLiteral("Slight rain showers"),
          .artwork = QStringLiteral("rain-showers"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 81,
          .description = QStringLiteral("Moderate rain showers"),
          .artwork = QStringLiteral("rain-showers"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 82,
          .description = QStringLiteral("Violent rain showers"),
          .artwork = QStringLiteral("heavy-rain"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 85,
          .description = QStringLiteral("Slight snow showers"),
          .artwork = QStringLiteral("snow-showers"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 86,
          .description = QStringLiteral("Heavy snow showers"),
          .artwork = QStringLiteral("heavy-snow"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 95,
          .description = QStringLiteral("Slight or moderate thunderstorm"),
          .artwork = QStringLiteral("thunderstorm"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 96,
          .description = QStringLiteral("Thunderstorm with slight hail"),
          .artwork = QStringLiteral("thunderstorm-hail"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 97,
          .description = QStringLiteral("Heavy thunderstorm"),
          .artwork = QStringLiteral("severe-thunderstorm"),
      },
      {
          .provider = QStringLiteral("openmeteo"),
          .code = 99,
          .description = QStringLiteral("Thunderstorm with heavy hail"),
          .artwork = QStringLiteral("thunderstorm-hail"),
      },
  };
  return entries;
}
QString WeatherIconMapper::description(const QString& provider, int code) {
  for (const auto& entry : catalogue()) {
    if (entry.provider == provider && entry.code == code) {
      return entry.description;
    }
  }
  return QStringLiteral("Unknown condition");
}
QString WeatherIconMapper::icon(const QString& provider, int code, bool is_day, bool daylight_available) {
  QString artwork = QStringLiteral("unavailable");
  for (const auto& entry : catalogue()) {
    if (entry.provider == provider && entry.code == code) {
      artwork = entry.artwork;
      break;
    }
  }
  if (artwork == "sunny") {
    if (!daylight_available) {
      return QStringLiteral("unavailable");
    }
    return is_day ? artwork : QStringLiteral("clear-night");
  }
  if (artwork == "mostly-sunny" || artwork == "partly-cloudy" || artwork == "mostly-cloudy") {
    if (!daylight_available) {
      return QStringLiteral("cloudy");
    }
    if (!is_day) {
      return artwork == "mostly-sunny" ? QStringLiteral("mostly-clear-night") : artwork + "-night";
    }
  }
  return artwork;
}
