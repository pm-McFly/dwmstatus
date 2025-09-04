/** ********************************************************************
 * DWM STATUS by <clement@6pi.fr>
 *
 * Compile with:
 * gcc -Wall -pedantic -std=c99 -lX11 -lpipewire-0.3 dwmstatus.c
 *
 **/

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <wchar.h>
#include <unistd.h>
#include <time.h>
#include <X11/Xlib.h>
#include <dirent.h>
#include <string.h>

#include <pipewire/pipewire.h>
#include <spa/pod/pod.h>

#define CPU_NBR 4
#define BAR_HEIGHT 15

#define MEMINFO_FILE "/proc/meminfo"

// PipeWire global state
static struct {
    struct pw_main_loop *loop;
    struct pw_context *context;
    struct pw_core *core;
    struct pw_registry *registry;
    struct pw_proxy *default_sink;
    uint32_t default_sink_id;
    int volume;
    int is_muted;
} pw_state = { 0 };

char *getBatteryPath(const char* filename);
int   getBattery();
int   getBatteryStatus();
int   getMemPercent();
void  getCpuUsage(int *cpu_percent);
char* getDateTime();
float getFreq(char *file);
char* getTempPath();
int   getTemperature();
void  getVolumePipeWireLibrary();
void  initPipeWire();
char* getBrightnessPath(const char* filename);
int   getBrightness();
void  setStatus(Display *dpy, char *str);
int   getWifiPercent();

char* vBar(int percent, int w, int h, char* fg_color, char* bg_color);
char* hBar(int percent, int w, int h, char* fg_color, char* bg_color);
int h2Bar(char *string, size_t size, int percent, int w, int h, char *fg_color, char *bg_color);
int hBarBordered(char *string, size_t size, int percent, int w, int h, char *fg_color, char *bg_color, char *border_color);
int getBatteryBar(char *string, size_t size, int w, int h);
void percentColorGeneric(char* string, int percent, int invert);


/* *******************************************************************
 * MAIN
 ******************************************************************* */

int
main(void)
{
  const int MSIZE = 1024;
  Display *dpy;
  char *status;

  int cpu_percent[CPU_NBR];
  char *datetime;
  int temp, wifi, brightness;
  char *cpu_bar[CPU_NBR];

  int mem_percent;
  char *mem_bar;

  char *fg_color = "#EEEEEE";
  char cpu_color[8];

  char bat0[256];

  if (!(dpy = XOpenDisplay(NULL))) {
    fprintf(stderr, "Cannot open display.\n");
    return EXIT_FAILURE;
  }

  // Initialize PipeWire
  initPipeWire();

  status = (char*) malloc(sizeof(char)*MSIZE);
  if(!status)
    return EXIT_FAILURE;

    while(1)
    {

      mem_percent = getMemPercent();
      mem_bar = hBar(mem_percent, 20, 9,  "#FF0000", "#444444");
      temp = getTemperature();
      datetime = getDateTime();
      getBatteryBar(bat0, 256, 30, 11);
      getVolumePipeWireLibrary(); // Get volume and mute status from PipeWire library
      brightness = getBrightness();
      getCpuUsage(cpu_percent);
      wifi = getWifiPercent();
      for(int i = 0; i < CPU_NBR; ++i)
      {
        percentColorGeneric(cpu_color, cpu_percent[i], 1);
        cpu_bar[i] = vBar(cpu_percent[i], 2, 13, cpu_color, "#444444");
      }

      // Modify the status string format to include the mute and brightness indicators
      int ret = snprintf(
                status,
                MSIZE,
                "^c%s^ [VOL %d%%%s] [BRIGHT %d%%] [CPU^f1^%s^f4^%s^f4^%s^f4^%s^f3^^c%s^] [MEM^f1^%s^f20^^c%s^] [W %d] [TEMP %d°C] %s^c%s^ %s ",
                fg_color,
                pw_state.volume,
                pw_state.is_muted ? " M" : "", // Add " M" if muted, otherwise an empty string
                brightness,
                cpu_bar[0],
                cpu_bar[1],
                cpu_bar[2],
                cpu_bar[3],
                fg_color,
                mem_bar,
                fg_color,
                wifi,
                temp,
                bat0, fg_color, datetime
                );
      if(ret >= MSIZE)
      fprintf(stderr, "error: buffer too small %d/%d\n", MSIZE, ret);

      free(datetime);
      for(int i = 0; i < CPU_NBR; ++i)
        free(cpu_bar[i]);

      free(mem_bar);

      setStatus(dpy, status);
      sleep(1);
    }

  /* USELESS
  free(status);
  XCloseDisplay(dpy);

  return EXIT_SUCESS;
  */
}

/* *******************************************************************
 * FUNCTIONS
 ******************************************************************* */

char* vBar(int percent, int w, int h, char* fg_color, char* bg_color)
{
  char *value;
  if((value = (char*) malloc(sizeof(char)*128)) == NULL)
    {
      fprintf(stderr, "Cannot allocate memory for buf.\n");
      exit(1);
    }
  char* format = "^c%s^^r0,%d,%d,%d^^c%s^^r0,%d,%d,%d^";

  int bar_height = (percent*h)/100;
  int y = (BAR_HEIGHT - h)/2;
  snprintf(value, 128, format, bg_color, y, w, h, fg_color, y + h-bar_height, w, bar_height);
  return value;
}

char* hBar(int percent, int w, int h, char* fg_color, char* bg_color)
{
  char *value;
  if((value = (char*) malloc(sizeof(char)*128)) == NULL)
    {
      fprintf(stderr, "Cannot allocate memory for buf.\n");
      exit(1);
    }
  char* format = "^c%s^^r0,%d,%d,%d^^c%s^^r0,%d,%d,%d^";

  int bar_width = (percent*w)/100;
  int y = (BAR_HEIGHT - h)/2;
  snprintf(value, 128, format, bg_color, y, w, h, fg_color, y, bar_width, h);
  return value;
}

int hBar2(char *string, size_t size, int percent, int w, int h, char *fg_color, char *bg_color)
{
  char *format = "^c%s^^r0,%d,%d,%d^^c%s^^r%d,%d,%d,%d^";
  int bar_width = (percent*w)/100;

  int y = (BAR_HEIGHT - h)/2;
  return snprintf(string, size, format, fg_color, y, bar_width, h, bg_color, bar_width, y, w - bar_width, h);
}

int hBarBordered(char *string, size_t size, int percent, int w, int h, char *fg_color, char *bg_color, char *border_color)
{
  char tmp[128];
  hBar2(tmp, 128, percent, w - 2, h -2, fg_color, bg_color);
  int y = (BAR_HEIGHT - h)/2;
  char *format = "^c%s^^r0,%d,%d,%d^^f1^%s";
  return snprintf(string, size, format, border_color, y, w, h, tmp);
}

void
setStatus(Display *dpy, char *str)
{
  XStoreName(dpy, DefaultRootWindow(dpy), str);
  XSync(dpy, False);
}

void percentColorGeneric(char* string, int percent, int invert)
{
  char *format = "#%X0%X000";
  int a = (percent*15)/100;
  int b = 15 - a;
  if(!invert) {
    snprintf(string, 8, format, b, a);
  }
  else {
    snprintf(string, 8, format, a, b);
  }
}

void percentColor(char* string, int percent)
{
  percentColorGeneric(string, percent, 0);
}

// New function to get the battery path dynamically
char *getBatteryPath(const char* filename) {
    DIR *dir;
    struct dirent *entry;
    char *path = NULL;

    dir = opendir("/sys/class/power_supply");
    if (dir == NULL) {
        perror("opendir");
        return NULL;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (strstr(entry->d_name, "BAT")) {
            size_t len = strlen("/sys/class/power_supply/") + strlen(entry->d_name) + strlen(filename) + 2;
            path = (char*)malloc(len);
            if (path) {
                snprintf(path, len, "/sys/class/power_supply/%s/%s", entry->d_name, filename);
                closedir(dir);
                return path;
            }
        }
    }

    closedir(dir);
    return NULL;
}

int getBatteryBar(char *string, size_t size, int w, int h)
{
  int percent = getBattery();

  char *bg_color = "#444444";
  char *border_color = "#EEEEEE";
  char fg_color[8];
  if(getBatteryStatus())
    memcpy(fg_color, border_color, 8);
  else
    percentColor(fg_color, percent);

  char tmp[128];
  hBarBordered(tmp, 128, percent, w -2, h, fg_color, bg_color, border_color);

  char *format = "%s^c%s^^f%d^^r0,%d,%d,%d^^f%d^";
  int y = (BAR_HEIGHT - 5)/2;
  return snprintf(string, size, format, tmp, border_color, w - 2, y, 2, 5, 2);
}

int
getBattery()
{
  FILE *fd;
  int energy_now;
  char *bat_now_file = getBatteryPath("charge_now");

  static int energy_full = -1;
  static char *bat_full_file = NULL;

  if (bat_full_file == NULL) {
      bat_full_file = getBatteryPath("charge_full");
      if (bat_full_file == NULL) {
          fprintf(stderr, "Error: Could not find battery full path.\n");
          if (bat_now_file) free(bat_now_file);
          return -1;
      }
  }

  if(energy_full == -1)
    {
      fd = fopen(bat_full_file, "r");
      if(fd == NULL) {
        fprintf(stderr, "Error opening energy_full.\n");
        return -1;
      }
      fscanf(fd, "%d", &energy_full);
      fclose(fd);
    }

  fd = fopen(bat_now_file, "r");
  if(fd == NULL) {
    fprintf(stderr, "Error opening energy_now.\n");
    if (bat_now_file) free(bat_now_file);
    return -1;
  }
  fscanf(fd, "%d", &energy_now);
  fclose(fd);

  if (bat_now_file) free(bat_now_file);
  return ((float)energy_now  / (float)energy_full) * 100;
}

/**
 * Return 0 if the battery is discharing, 1 if it's full or is
 * charging, -1 if an error occured.
 **/
int
getBatteryStatus()
{
  FILE *fd;
  char first_letter;
  char *bat_status_file = getBatteryPath("status");

  if (bat_status_file == NULL) {
      fprintf(stderr, "Error: Could not find battery status path.\n");
      return -1;
  }

  if( NULL == (fd = fopen(bat_status_file, "r"))) {
    if (bat_status_file) free(bat_status_file);
    return -1;
  }

  fread(&first_letter, sizeof(char), 1, fd);
  fclose(fd);
  if (bat_status_file) free(bat_status_file);

  if(first_letter == 'D')
    return 0;

  return 1;
}

int
getMemPercent()
{
  FILE *fd;
  int mem_total;
  int mem_free;
  int mem_available;
  fd = fopen(MEMINFO_FILE, "r");
  if(fd == NULL) {
    fprintf(stderr, "Error opening energy_full.\n");
    return -1;
  }
  fscanf(fd, "MemTotal:%*[ ]%d kB\nMemFree:%*[ ]%d kB\nMemAvailable:%*[ ]%d", &mem_total, &mem_free, &mem_available);
  fclose (fd);
  return ((float)(mem_total-mem_available)/(float)mem_total) * 100;
}


void
getCpuUsage(int* cpu_percent)
{
  size_t len = 0;
  char *line = NULL;
  int i;
  long int idle_time, other_time;
  char cpu_name[8];

  static int new_cpu_usage[CPU_NBR][4];
  static int old_cpu_usage[CPU_NBR][4];

  FILE *f;
  if(NULL == (f = fopen("/proc/stat", "r")))
    return;

  for(i = 0; i < CPU_NBR; ++i)
    {
      getline(&line,&len,f);
      sscanf(
             line,
             "%s %d %d %d %d",
             cpu_name,
             &new_cpu_usage[i][0],
             &new_cpu_usage[i][1],
             &new_cpu_usage[i][2],
             &new_cpu_usage[i][3]
             );

      if(line != NULL)
        {
          free(line);
          line = NULL;
        }

      idle_time = new_cpu_usage[i][3] - old_cpu_usage[i][3];
      other_time = new_cpu_usage[i][0] - old_cpu_usage[i][0]
        + new_cpu_usage[i][1] - old_cpu_usage[i][1]
        + new_cpu_usage[i][2] - old_cpu_usage[i][2];

      if(idle_time + other_time != 0)
        cpu_percent[i] = (other_time*100)/(idle_time + other_time);
      else
        cpu_percent[i] = 0;

      old_cpu_usage[i][0] = new_cpu_usage[i][0];
      old_cpu_usage[i][1] = new_cpu_usage[i][1];
      old_cpu_usage[i][2] = new_cpu_usage[i][2];
      old_cpu_usage[i][3] = new_cpu_usage[i][3];
    }

    fclose(f);
}

float
getFreq(char *file)
{
  FILE *fd;
  char *freq;
  float ret;

  freq = (char*) malloc(10);
  fd = fopen(file, "r");
  if(fd == NULL)
    {
      fprintf(stderr, "Cannot open '%s' for reading.\n", file);
      exit(1);
    }

  fgets(freq, 10, fd);
  fclose(fd);

  ret = atof(freq)/1000000;
  free(freq);
  return ret;
}

char *
getDateTime()
{
  char *buf;
  time_t result;
  struct tm *resulttm;

  if((buf = (char*) malloc(sizeof(char)*65)) == NULL)
    {
      fprintf(stderr, "Cannot allocate memory for buf.\n");
      exit(1);
    }

  result = time(NULL);
  resulttm = localtime(&result);
  if(resulttm == NULL)
    {
      fprintf(stderr, "Error getting localtime.\n");
      exit(1);
    }

  if(!strftime(buf, sizeof(char)*65-1, "[%a %b %d] [%H:%M]", resulttm))
    {
      fprintf(stderr, "strftime is 0.\n");
      exit(1);
    }

  return buf;
}

char* getTempPath() {
    DIR *dir;
    struct dirent *entry;
    char *path = NULL;
    char path_buf[256];

    dir = opendir("/sys/class/hwmon");
    if (dir == NULL) {
        perror("opendir");
        return NULL;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        snprintf(path_buf, sizeof(path_buf), "/sys/class/hwmon/%s/temp1_input", entry->d_name);
        if (access(path_buf, F_OK) != -1) {
            path = strdup(path_buf);
            break;
        }
    }

    closedir(dir);
    return path;
}

int
getTemperature()
{
  int temp;
  char* temp_path = getTempPath();
  if (temp_path == NULL) {
    fprintf(stderr, "Error: Could not find temperature path.\n");
    return -1;
  }
  
  FILE *fd = fopen(temp_path, "r");
  if(fd == NULL)
    {
      fprintf(stderr, "Error opening %s\n", temp_path);
      free(temp_path);
      return -1;
    }
  fscanf(fd, "%d", &temp);
  fclose(fd);
  free(temp_path);

  return temp / 1000;
}

int
getWifiPercent()
{
  //size_t len = 0;
  int percent = 0;
  //char line[512] = {'\n'};
  FILE *fd = fopen("/proc/net/wireless", "r");
  if(fd == NULL)
    {
      fprintf(stderr, "Error opening wireless info");
      return -1;
    }
  fscanf(fd, "%*[^\n]\n%*[^\n]\n%*s %*[0-9] %d", &percent);
  fclose(fd);
  return percent;
}

char* getBrightnessPath(const char* filename) {
    DIR *dir;
    struct dirent *entry;
    char *path = NULL;
    char path_buf[256];

    dir = opendir("/sys/class/backlight");
    if (dir == NULL) {
        perror("opendir");
        return NULL;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        snprintf(path_buf, sizeof(path_buf), "/sys/class/backlight/%s/%s", entry->d_name, filename);
        if (access(path_buf, F_OK) != -1) {
            path = strdup(path_buf);
            break;
        }
    }

    closedir(dir);
    return path;
}

int
getBrightness()
{
  int brightness = -1;
  int max_brightness = -1;

  char* brightness_path = getBrightnessPath("brightness");
  char* max_brightness_path = getBrightnessPath("max_brightness");

  if (brightness_path == NULL || max_brightness_path == NULL) {
      fprintf(stderr, "Error: Could not find brightness paths.\n");
      if (brightness_path) free(brightness_path);
      if (max_brightness_path) free(max_brightness_path);
      return -1;
  }

  FILE *fd_bright = fopen(brightness_path, "r");
  if(fd_bright == NULL)
    {
      fprintf(stderr, "Error opening %s\n", brightness_path);
      free(brightness_path);
      free(max_brightness_path);
      return -1;
    }
  fscanf(fd_bright, "%d", &brightness);
  fclose(fd_bright);

  FILE *fd_max = fopen(max_brightness_path, "r");
  if(fd_max == NULL)
    {
      fprintf(stderr, "Error opening %s\n", max_brightness_path);
      free(brightness_path);
      free(max_brightness_path);
      return -1;
    }
  fscanf(fd_max, "%d", &max_brightness);
  fclose(fd_max);

  free(brightness_path);
  free(max_brightness_path);

  if (max_brightness > 0) {
      return (int)(((float)brightness / (float)max_brightness) * 100);
  }

  return -1;
}

static void on_core_info(void *data, const struct pw_core_info *info) {
    uint32_t default_sink_id = info->default_sink_id;
    if (default_sink_id != 0) {
        pw_state.default_sink_id = default_sink_id;
    }
}

static void on_object_added(void *data, uint32_t id, const struct pw_proxy *proxy) {
    if (id == pw_state.default_sink_id) {
        pw_state.default_sink = pw_proxy_ref(proxy);
    }
}

static void on_object_removed(void *data, uint32_t id) {
    if (id == pw_state.default_sink_id) {
        pw_proxy_unref(pw_state.default_sink);
        pw_state.default_sink = NULL;
    }
}

static const struct pw_core_events core_events = {
    PW_VERSION_CORE_EVENTS,
    .info = on_core_info,
};

static const struct pw_registry_events registry_events = {
    PW_VERSION_REGISTRY_EVENTS,
    .global = on_object_added,
    .global_remove = on_object_removed,
};

static void on_sink_info(void *data, const struct pw_node_info *info) {
    const struct spa_pod *params;
    struct spa_pod_object *props;
    float volume;
    bool mute;

    if (!info || !info->props)
        return;

    params = spa_pod_find_prop(info->props, NULL, SPA_PROP_volume);
    if (params) {
        props = spa_pod_get_object(params);
        if (spa_pod_object_get(props, SPA_PROP_volume, "f", &volume) >= 0) {
            pw_state.volume = (int)(volume * 100);
        }
    }

    params = spa_pod_find_prop(info->props, NULL, SPA_PROP_mute);
    if (params) {
        props = spa_pod_get_object(params);
        if (spa_pod_object_get(props, SPA_PROP_mute, "b", &mute) >= 0) {
            pw_state.is_muted = mute;
        }
    }
}

static const struct pw_node_events sink_events = {
    PW_VERSION_NODE_EVENTS,
    .info = on_sink_info,
};

void initPipeWire() {
    pw_init(NULL, NULL);

    pw_state.loop = pw_main_loop_new(NULL);
    if (!pw_state.loop) {
        fprintf(stderr, "Failed to create PipeWire main loop.\n");
        return;
    }

    pw_state.context = pw_context_new(pw_state.loop, NULL, 0);
    if (!pw_state.context) {
        fprintf(stderr, "Failed to create PipeWire context.\n");
        return;
    }

    pw_state.core = pw_context_connect(pw_state.context, NULL, 0);
    if (!pw_state.core) {
        fprintf(stderr, "Failed to connect to PipeWire core.\n");
        return;
    }

    pw_core_add_listener(pw_state.core, &core_events, NULL);

    pw_state.registry = pw_core_get_registry(pw_state.core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(pw_state.registry, &registry_events, NULL);

    pw_main_loop_run(pw_state.loop);
    
    if (pw_state.default_sink) {
        pw_proxy_add_listener(pw_state.default_sink, &sink_events, NULL);
    }
}

/**
 * Updates the global volume and mute state from the PipeWire library.
 */
void getVolumePipeWireLibrary()
{
    if (pw_state.loop) {
        pw_main_loop_run(pw_state.loop);
    }
}
