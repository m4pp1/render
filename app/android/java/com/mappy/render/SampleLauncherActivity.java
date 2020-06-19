/* Copyright (c) 2019, Arm Limited and Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0 the "License";
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package com.mappy.render;

import android.Manifest;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.support.annotation.NonNull;
import android.support.design.widget.TabLayout;
import android.support.v4.app.ActivityCompat;
import android.support.v4.content.ContextCompat;
import android.support.v4.view.ViewPager;
import android.support.v7.app.AppCompatActivity;
import android.support.v7.widget.Toolbar;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.ListView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;

public class SampleLauncherActivity extends AppCompatActivity {

    private TabLayout tabLayout;
    private ViewPager viewPager;

    @Override
    protected void onCreate(Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        Toolbar toolbar = findViewById(R.id.toolbar);
        setSupportActionBar(toolbar);

        List<Sample> sampleList = new ArrayList<>();

        /*{
            Sample test = new Sample("0", "plap", "plapping");
            sampleList.add(test);
        }

        {
            Sample test = new Sample("1", "woo", "yay");
            sampleList.add(test);
        }*/

        AdapterView.OnItemClickListener clickListener = new AdapterView.OnItemClickListener() {
            public void onItemClick(AdapterView<?> parent, View view, int position, long id) {
                String sampleId = ((Sample)parent.getItemAtPosition(position)).getId();
                // build args
                List<String> args = new ArrayList<>();
                args.add("--sample");
                args.add(sampleId);
                setArguments(args);
                // launch activity
                Intent intent = new Intent(
                    SampleLauncherActivity.this,
                    NativeSampleActivity.class);
                startActivity(intent);
            }
        };

        // load our samples library
        // nb. native_lib_name is defined in strings.xml
        if (loadNativeLibrary(getResources().getString(R.string.native_lib_name)))
        {
            // make some kind of function call as a test
            File external_files_dir = getExternalFilesDir("");
            File temp_files_dir = getCacheDir();

            initFilePath(external_files_dir.toString(), temp_files_dir.toString());

            sampleList = Arrays.asList(getSamples());

            // tbh it isn't really clear what this does, but...
            // - we do have NativeSampleActivity in this folder
            // - ANativeActivity_onCreate exists in android_native_app_glue.c
            //   and looking vulkan_samples, it seems that had gone
            //   android_main <- android_app_entry <- android_app_create <- ANativeActivity_onCreate
            /*Intent intent = new Intent(SampleLauncherActivity.this,
                    NativeSampleActivity.class);
            startActivity(intent);*/
        }

        ListView listView = findViewById(R.id.sample_list);
        SampleArrayAdapter sampleArrayAdapter = new SampleArrayAdapter(this,
                sampleList);
        listView.setAdapter(sampleArrayAdapter);
        listView.setOnItemClickListener(/*this.*/clickListener); // use the lambda for now
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        super.onCreateOptionsMenu(menu);
        getMenuInflater().inflate(R.menu.main_menu, menu);
        return true;
    }

    @Override
    public boolean onPrepareOptionsMenu(Menu menu) {
        super.onPrepareOptionsMenu(menu);
        /*MenuItem checkable = menu.findItem(R.id.menu_benchmark_mode);
        checkable.setChecked(isBenchmarkMode);

        checkable = menu.findItem(R.id.menu_headless);
        checkable.setChecked(isHeadless);*/
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item) {
        switch(item.getItemId()) {
            /*case R.id.filter_button:
                dialog.show(getSupportFragmentManager(), "filter");
                return true;
            case R.id.menu_run_samples:
                String category = "";
                List<String> filterTags = new ArrayList<>();
                ViewPagerAdapter adapter = ((ViewPagerAdapter)viewPager.getAdapter());
                if(adapter != null) {
                    category = adapter.getCurrentFragment().getCategory();
                    filterTags = adapter.getFilter();
                }
                args.add("--batch");
                args.add(category);
                args.addAll(filterTags);
                setArguments(args);
                Intent intent = new Intent(SampleLauncherActivity.this,
                        NativeSampleActivity.class);
                startActivity(intent);
                return true;
            case R.id.menu_benchmark_mode:
                isBenchmarkMode = !item.isChecked();
                item.setChecked(isBenchmarkMode);
                return true;
            case R.id.menu_headless:
                isHeadless = !item.isChecked();
                item.setChecked(isHeadless);
                return true;*/
            default:
                return super.onOptionsItemSelected(item);
        }
    }

    /*private HashMap<String, List<Sample>> categorize(@NonNull List<Sample> sampleList) {
        HashMap<String, List<Sample>> sampleMap = new HashMap<>();
        for(Sample sample : sampleList) {
            List<Sample> sampleListCategory = sampleMap.get(sample.getCategory());
            if(sampleListCategory == null) {
                sampleListCategory = new ArrayList<>();
            }
            sampleListCategory.add(sample);
            sampleMap.put(sample.getCategory(), sampleListCategory);
        }
        return sampleMap;
    }*/

    private boolean loadNativeLibrary(String native_lib_name) {
        boolean status = true;

        try {
            System.loadLibrary(native_lib_name);
        } catch (UnsatisfiedLinkError e) {
            Toast
                .makeText(getApplicationContext(),
                          "Native code library failed to load.",
                          Toast.LENGTH_SHORT)
                .show();

            status = false;
        }

        return status;
    }

    private void setArguments(List<String> args) {
        /*if (isBenchmarkMode) {
            args.add("--benchmark");
            args.add("2000");
        }
        if (isHeadless) {
            args.add("--headless");
        }*/
        String[] argArray = new String[args.size()];
        sendArguments(args.toArray(argArray));
        args.clear();
    }

    private native void initFilePath(String external_dir, String temp_path);
    private native Sample[] getSamples();
    private native void sendArguments(String[] args);
}
