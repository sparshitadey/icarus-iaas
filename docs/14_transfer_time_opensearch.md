# 14 -- Input Transfer Times From OpenSearch

> How the input stage-in (copy) times for a grid run were read from OpenSearch, and how to export the numbers for a new run. 📥

---

The jobs' input files are copied to the worker before `lar` starts. For the NERSC runs this was checked in the `fife-dh-*` index on Landscape (the data-handling records), using the `transfer_time` field. For the 2 Oct NERSC run (cluster 30500191) this gave 500 transfers with a median of 14 s, a 90th percentile of 25 s and a maximum of 37 s, below 0.3% of a roughly 3 h job (`docs/13`). The same check on the per-node runs is worth repeating when the number of jobs per node changes, since the copies share one node's bandwidth.

## Visualisation Template

Open this in a browser while logged in to Landscape. It builds a histogram of `transfer_time`, split by `cluster`:

```text
https://landscape.fnal.gov/osprod/app/visualize#/create?type=histogram&indexPattern=fife-dh-*&_g=(filters:!(),refreshInterval:(pause:!t,value:0),time:(from:'<START_UTC>',to:'<END_UTC>'))&_a=(filters:!(),linked:!f,query:(language:lucene,query:'JobsubJobId:(<CLUSTER_1>.*@<JOBSUB_SERVER_1>.fnal.gov%20OR%20<CLUSTER_2>.*@<JOBSUB_SERVER_2>.fnal.gov)%20AND%20SourcePath:root*%20'),uiState:(vis:(colors:('<CLUSTER_1>':%23ddca73))),vis:(aggs:!((enabled:!t,id:'1',params:(),schema:metric,type:count),(enabled:!t,id:'2',params:(extended_bounds:(max:'',min:''),field:transfer_time,has_extended_bounds:!f,interval:auto,min_doc_count:!f),schema:segment,type:histogram),(enabled:!t,id:'3',params:(field:cluster,missingBucket:!f,missingBucketLabel:Missing,order:desc,orderBy:'1',otherBucket:!f,otherBucketLabel:Other,size:5),schema:group,type:terms)),params:(addLegend:!t,addTimeMarker:!f,addTooltip:!t,categoryAxes:!((id:CategoryAxis-1,labels:(filter:!t,show:!t,truncate:100),position:bottom,scale:(type:linear),show:!t,style:(),title:(),type:category)),grid:(categoryLines:!f),labels:(show:!f),legendPosition:right,seriesParams:!((data:(id:'1',label:Count),drawLinesBetweenPoints:!t,lineWidth:2,mode:stacked,show:!t,showCircles:!t,type:histogram,valueAxis:ValueAxis-1)),thresholdLine:(color:%23E7664C,show:!f,style:full,value:10,width:1),times:!(),type:histogram,valueAxes:!((id:ValueAxis-1,labels:(filter:!f,rotate:0,show:!t,truncate:100),name:LeftAxis-1,position:left,scale:(mode:normal,type:linear),show:!t,style:(),title:(text:Count),type:value))),title:'',type:histogram))
```

Replace the placeholders:

| Placeholder | What to put | Example form |
|---|---|---|
| `<START_UTC>`, `<END_UTC>` | The time window of the run, in UTC, ISO format | `2026-10-16T16:34:13.869Z` |
| `<CLUSTER_1>`, `<CLUSTER_2>` | The cluster numbers from `jobsub_submit` / the FIFE dashboard | `94212260` |
| `<JOBSUB_SERVER_1>`, `<JOBSUB_SERVER_2>` | The jobsub server each cluster was submitted through | `jobsub02` |

If the run is a single cluster, drop the `OR` part so the query reads `JobsubJobId:(<CLUSTER_1>.*@<JOBSUB_SERVER_1>.fnal.gov) AND SourcePath:root*`. The `SourcePath:root*` clause keeps the xrootd reads only; change it to look at other protocols or paths.

## Changing the View

- Edit the Lucene query in the search bar to filter on other fields (for example one cluster, one site, or one file path).
- Change the time range at the top right, or the `from` and `to` in the URL.
- Change the `Group by` field (`cluster` here) in the right-hand panel to split by node, site or something else.
- Change the Y-axis metric from `Count` to an average or percentile of `transfer_time` for a summary instead of a histogram.

## Exporting the Data

1. Run the visualisation so the histogram is drawn.
2. Open **Inspect** (top right of the visualisation).
3. Choose **Download CSV** and pick the formatted or raw version (the menu wording can differ slightly between OpenSearch Dashboards versions).
4. Save the CSV next to the other run CSVs and make the histogram, median and percentiles from it with `analysis/notebooks/dnnroi/transfer_time.ipynb` (set `CSV_PATH`, and `BINNED = True` for the Inspect export).

> 💡 The histogram export holds binned counts. If you need one row per transfer (for a median and percentiles), try Discover on the same index and query with the `transfer_time`, `cluster` and `SourcePath` columns added, and export from there if your account allows it.
